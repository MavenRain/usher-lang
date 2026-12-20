#include "proof/protocol.h"
#include <string.h>

static const unsigned char magic[8] = {'U','S','H','E','R','P','0','1'};

uint32_t padding(const Circuit *c) {
  for (uint32_t k = MIN_LOG; k <= MAX_LOG; k++) {
    uint32_t n = 1u << k;
    if (c->rows < n && c->variables <= n - 3 - 3*k - BLOCK*QUERIES) return k;
  }
  return 0;
}

uint32_t queries(uint32_t leaves) {
  return leaves <= QUERIES ? leaves : QUERIES;
}

size_t proof_length(uint32_t k, size_t *split) {
  if (k < MIN_LOG || k > MAX_LOG) return 0;
  uint32_t n = 1u << k, m = 2*n;
  /* Header, nonce, first root, masked cubic messages, three final
     forms and one blind dot product. */
  size_t body = 12 + 2*HASH_SIZE + 32*(3*k + 4);
  size_t auth = 0;
  for (unsigned j = 0; j < STAGES; j++) {
    uint32_t leaves = m/BLOCK;
    size_t path = BLOCK * (j ? 32u : 64u) + HASH_SIZE;
    for (uint32_t level = leaves; level > 1; level /= 2) path += 2*HASH_SIZE;
    auth += path * queries(leaves);
    n /= BLOCK;
    m /= BLOCK/2;
    body += 64*FOLDS;
    if (j + 1 < STAGES) body += HASH_SIZE + 32*(1 + queries(leaves));
    else body += 32*n;
  }
  if (split) *split = body;
  return body + auth;
}

size_t proof_limit(void) {
  return proof_length(MAX_LOG, NULL);
}

/* At most 128 draws per limb. Failure of the source or rejection
   limit aborts the proof. Independent of any wire or proof opening. */
int coins(FILE *stream, K *out, uint32_t n) {
  uint32_t buf[1024];
  size_t pos = 1024;
  for (uint32_t i = 0; i < n; i++) {
    for (unsigned j = 0; j < 8; j++) {
      uint32_t x;
      unsigned tries = 0;
      do {
        if (++tries > 128) return 0;
        if (pos == 1024) {
          if (fread(buf, sizeof buf, 1, stream) != 1) return 0;
          pos = 0;
        }
        x = buf[pos++];
      } while (x >= 2*PRIME);
      out[i].v[j] = x >= PRIME ? x - PRIME : x;
    }
  }
  return 1;
}

int message(Transcript *t, unsigned char *buf, size_t n) {
  if (n > t->split - t->pos) return 0;
  if (t->random) memcpy(t->data + t->pos, buf, n);
  else memcpy(buf, t->data + t->pos, n);
  absorb(&t->state, buf, n);
  t->pos += n;
  return 1;
}

int opening(Transcript *t, unsigned char *buf, size_t n) {
  if (n > t->size - t->auth) return 0;
  if (t->random) memcpy(t->data + t->auth, buf, n);
  else memcpy(buf, t->data + t->auth, n);
  t->auth += n;
  return 1;
}

int start_transcript(Transcript *t, const Program *p, uint32_t k,
                     const unsigned char statement[176], FILE *random,
                     const Proof *proof) {
  unsigned char header[12], expected[12];
  memset(t, 0, sizeof *t);
  t->size = proof_length(k, &t->split);
  if (!t->size || t->size != proof->size || !proof->data) return 0;
  t->random = random;
  t->auth = t->split;
  t->data = proof->data;
  memcpy(expected, magic, 8);
  put_le(expected + 8, k, 4);
  memcpy(header, expected, 12);
  if (random && fread(t->nonce.bytes, HASH_SIZE, 1, random) != 1) return 0;
  xof_start(&t->state);
  absorb(&t->state, "Ufs0001", 7);
  if (!message(t, header, 12) || memcmp(header, expected, 12) ||
      !message(t, t->nonce.bytes, HASH_SIZE)) return 0;
  absorb(&t->state, statement, STATEMENT_SIZE);
  absorb_u32(&t->state, p->draft ? UINT32_C(1) : UINT32_C(0));
  absorb_machine(&t->state, p);
  return 1;
}

int element(Transcript *t, K *a) {
  unsigned char bytes[32];
  if (t->random) k_write(bytes, *a);
  return message(t, bytes, sizeof bytes) && k_read(a, bytes);
}

/* One prefix per challenge. Keep the whole transcript and chain a
   distinct 48-byte marker into the next prefix, even for small tables. */
static void draw(Transcript *t, Challenge role, unsigned char *buf, uint32_t n) {
  absorb_u32(&t->state, ++t->challenges);
  absorb_u32(&t->state, role);
  absorb_u32(&t->state, n);
  Sponge copy = t->state;
  xof_finish(&copy, buf, n);
  absorb(&t->state, buf, HASH_SIZE);
}

K challenge(Transcript *t, Challenge role) {
  unsigned char buf[HASH_SIZE + 64];
  K out;
  uint32_t high = 0;
  draw(t, role, buf, sizeof buf);
  for (unsigned i = 0; i < 8; i++) {
    out.v[i] = (uint32_t)(word_le(buf + HASH_SIZE + 8*i) % PRIME);
    if (i) high |= out.v[i];
  }
  if (!high) {
    if (role == OUTSIDE) out.v[1] = 1;
    else if (out.v[0] < 2) out.v[0] += 2;
  }
  return out;
}

void locations(Transcript *t, uint32_t *indices, uint32_t leaves) {
  unsigned char buf[HASH_SIZE + 4*QUERIES];
  uint32_t n = queries(leaves);
  draw(t, SAMPLES, buf, HASH_SIZE + 4*n);
  for (uint32_t i = 0; i < n; i++) {
    const unsigned char *p = buf + HASH_SIZE + 4*i;
    uint32_t x = (uint32_t)p[0] | (uint32_t)p[1] << 8 |
                 (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    indices[i] = leaves == n ? i : x & (leaves - 1);
  }
}
