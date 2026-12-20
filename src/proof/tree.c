/* Salt internal nodes as well as leaves. Paths always carry the
   complete block, a leaf salt, then one sibling and salt per level. */
#include "proof/protocol.h"
#include <stdlib.h>
#include <string.h>

void release_tree(Oracle *o) {
  free(o->nodes);
  free(o->left);
  free(o->right);
  memset(o, 0, sizeof *o);
}

static void node_hash(const Transcript *t, const Oracle *o, uint32_t index,
                      const Label *salt, const unsigned char *data, size_t size,
                      Label *hash) {
  Sponge s;
  xof_start(&s);
  absorb(&s, "Umt0001", 7);
  absorb(&s, t->nonce.bytes, HASH_SIZE);
  absorb_u32(&s, o->stage);
  absorb_u32(&s, o->leaves);
  absorb_u32(&s, index);
  absorb(&s, salt->bytes, HASH_SIZE);
  absorb(&s, data, size);
  xof_finish(&s, hash->bytes, HASH_SIZE);
}

static void parent(const Transcript *t, const Oracle *o, uint32_t index,
                   const Label *salt, const Label *l, const Label *r, Label *out) {
  unsigned char buf[2*HASH_SIZE];
  memcpy(buf, l->bytes, HASH_SIZE);
  memcpy(buf + HASH_SIZE, r->bytes, HASH_SIZE);
  node_hash(t, o, index, salt, buf, sizeof buf, out);
}

static void pack_leaf(const Oracle *o, uint32_t index, unsigned char *buf) {
  for (unsigned i = 0; i < BLOCK; i++) {
    uint32_t pos = index + i*o->leaves;
    k_write(buf, o->left[pos]);
    buf += 32;
    if (!o->stage) {
      k_write(buf, o->right[pos]);
      buf += 32;
    }
  }
}

static K *encode(const K *source, uint32_t n, uint32_t m) {
  K *data = calloc(m, sizeof *data);
  if (!data) return NULL;
  memcpy(data, source, n * sizeof *data);
  if (fft(data, m, 31)) return data;
  free(data);
  return NULL;
}

int commit_tree(Transcript *t, Oracle *o, uint32_t stage,
                const K *left, const K *right, uint32_t n, uint32_t m) {
  memset(o, 0, sizeof *o);
  if (stage >= STAGES || n > m || m < BLOCK || m > 2*MAX_SIZE || (m & (m-1))) return 0;
  o->stage = stage;
  o->leaves = m/BLOCK;
  if (t->random) {
    o->left = encode(left, n, m);
    if (!stage) o->right = encode(right, n, m);
    o->nodes = calloc(2*o->leaves, sizeof *o->nodes);
    if (!o->left || (!stage && !o->right) || !o->nodes) return 0;
    for (uint32_t i = 2*o->leaves-1; i; i--) {
      Node *node = o->nodes + i;
      if (fread(node->salt.bytes, HASH_SIZE, 1, t->random) != 1) return 0;
      if (i >= o->leaves) {
        unsigned char buf[BLOCK*64];
        pack_leaf(o, i - o->leaves, buf);
        node_hash(t, o, i, &node->salt, buf, BLOCK*(stage ? 32u : 64u), &node->hash);
      } else {
        parent(t, o, i, &node->salt, &o->nodes[2*i].hash, &o->nodes[2*i+1].hash,
               &node->hash);
      }
    }
    o->root = o->nodes[1].hash;
  }
  return message(t, o->root.bytes, HASH_SIZE);
}

int read_block(Transcript *t, const Oracle *o, uint32_t index, K combine, K values[BLOCK]) {
  unsigned char buf[BLOCK*64];
  size_t stride = o->stage ? 32 : 64;
  if (index >= o->leaves) return 0;
  if (t->random) pack_leaf(o, index, buf);
  if (!opening(t, buf, BLOCK*stride)) return 0;
  for (unsigned i = 0; i < BLOCK; i++) {
    if (!k_read(&values[i], buf + i*stride)) return 0;
    if (!o->stage) {
      K pad;
      if (!k_read(&pad, buf + i*stride + 32)) return 0;
      values[i] = k_add(pad, k_mul(combine, values[i]));
    }
  }
  uint32_t node = index + o->leaves;
  Label salt, hash;
  if (t->random) salt = o->nodes[node].salt;
  if (!opening(t, salt.bytes, HASH_SIZE)) return 0;
  node_hash(t, o, node, &salt, buf, BLOCK*stride, &hash);
  while (node > 1) {
    Label sibling;
    if (t->random) {
      sibling = o->nodes[node ^ 1u].hash;
      salt = o->nodes[node/2].salt;
    }
    if (!opening(t, sibling.bytes, HASH_SIZE) || !opening(t, salt.bytes, HASH_SIZE)) return 0;
    if (node & 1) parent(t, o, node/2, &salt, &sibling, &hash, &hash);
    else parent(t, o, node/2, &salt, &hash, &sibling, &hash);
    node /= 2;
  }
  return !memcmp(o->root.bytes, hash.bytes, HASH_SIZE);
}
