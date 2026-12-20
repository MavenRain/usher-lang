#include "proof/protocol.h"
#include <stdlib.h>
#include <string.h>

static K fresh(uint32_t i) {
  K k;
  for (unsigned j = 0; j < 8; j++) k.v[j] = fp_pow(31, 71*i + 23*j);
  return k;
}

/* Compare every root block to direct coefficient folding and Horner
   evaluation, and the batched constraint to the direct polynomial. */
static int algebra(void) {
  K data[512] = {{{0}}}, a[256], z[4], answer[32], w[16], expected_w[16];
  uint32_t indices[32], y[32];
  for (unsigned i = 0; i < 4; i++) z[i] = fresh(300+i);
  for (unsigned i = 0; i < 256; i++) data[i] = a[i] = fresh(i);
  if (!fft(data, 512, 31)) return 0;
  for (unsigned j = 0; j < FOLDS; j++)
    for (unsigned i = 0; i < (128u >> j); i++)
      a[i] = k_add(k_mul(a[2*i], k_sub(K_ONE, z[j])), k_mul(a[2*i+1], z[j]));
  uint32_t omega = fp_pow(31, (PRIME-1)/512);
  for (unsigned i = 0; i < 32; i++) {
    K block[BLOCK], at = K_ZERO;
    for (unsigned j = 0; j < BLOCK; j++) block[j] = data[i + j*32];
    uint32_t x = fp_mul(31, fp_pow(omega, i));
    y[i] = fp_pow(x, BLOCK);
    at.v[0] = y[i];
    answer[i] = k_eval(a, 16, at);
    indices[i] = i;
    if (!k_equal(fold_block(block, x, z), answer[i])) return 0;
  }
  indices[31] = 5;
  answer[31] = answer[5];
  for (unsigned i = 0; i < 16; i++) expected_w[i] = w[i] = fresh(400+i);
  K claim = k_dot(w, a, 16), u = fresh(500), outside = k_eval(a, 16, u);
  K shift_z = fresh(501);
  K expected_claim = k_add(claim, k_mul(shift_z, outside));
  K upow = shift_z;
  for (unsigned k = 0; k < 16; k++) {
    expected_w[k] = k_add(expected_w[k], upow);
    upow = k_mul(upow, u);
  }
  K qpow = k_mul(shift_z, shift_z);
  for (unsigned i = 0; i < 32; i++) {
    expected_claim = k_add(expected_claim, k_mul(answer[i], qpow));
    uint32_t yk = 1;
    for (unsigned k = 0; k < 16; k++) {
      expected_w[k] = k_add(expected_w[k], k_scale(qpow, yk));
      yk = fp_mul(yk, y[indices[i]]);
    }
    qpow = k_mul(qpow, shift_z);
  }
  if (!shift_weights(w, &claim, 16, 32, u, outside, indices, answer, shift_z))
    return 0;
  if (!k_equal(claim, expected_claim) || !k_equal(claim, k_dot(w, a, 16))) return 0;
  for (unsigned k = 0; k < 16; k++)
    if (!k_equal(w[k], expected_w[k])) return 0;
  return 1;
}

static int paths(Transcript *t, K *a, K *b) {
  Oracle o;
  K block[BLOCK];
  int ok = commit_tree(t, &o, 0, a, b, 64, 128);
  if (ok) ok = read_block(t, &o, 3, fresh(15), block);
  release_tree(&o);
  return ok;
}

static int tree(void) {
  unsigned char buf[4096];
  Transcript t = {0};
  K a[64], b[64], out;
  t.random = tmpfile();
  if (!t.random) return 0;
  t.size = sizeof buf;
  t.data = buf;
  t.split = t.auth = HASH_SIZE;
  xof_start(&t.state);
  for (unsigned i = 0; i < 64; i++) {
    a[i] = fresh(i);
    b[i] = fresh(3*i);
  }
  memset(buf, 0, sizeof buf);
  memset(buf, 255, 128 * 4);
  int ok = fwrite(buf, 1, sizeof buf, t.random) == sizeof buf &&
           !fseek(t.random, 0, SEEK_SET) && !coins(t.random, &out, 1);
  memset(buf + 127 * 4, 0, 4);
  ok = ok && !fseek(t.random, 0, SEEK_SET) &&
       fwrite(buf, 1, sizeof buf, t.random) == sizeof buf &&
       !fseek(t.random, 0, SEEK_SET) && coins(t.random, &out, 1) &&
       k_equal(out, K_ZERO);
  for (size_t i = 0; i < sizeof buf; i++) buf[i] = (unsigned char)(i * 37u + 13u);
  ok = ok && !fseek(t.random, 0, SEEK_SET) &&
       fwrite(buf, 1, sizeof buf, t.random) == sizeof buf &&
       !fseek(t.random, 0, SEEK_SET) && paths(&t, a, b);
  if (fclose(t.random) || !ok) return 0;
  t.random = NULL;
  size_t end = t.auth;
  const size_t change[] = {0, 48, 80, 1072, 1120, 1168, end - 1};
  for (unsigned i = 0; i <= sizeof change / sizeof change[0]; i++) {
    t.pos = 0;
    t.auth = HASH_SIZE;
    if (i) buf[change[i-1]] ^= 1;
    if (paths(&t, NULL, NULL) != (i == 0)) return 0;
    if (i) buf[change[i-1]] ^= 1;
  }
  return 1;
}

static int formats(void) {
  const size_t body[] = {126812, 127420, 128540};
  const size_t full[] = {8433500, 9191868, 10389020};
  if (proof_length(19, NULL) || proof_length(23, NULL)) return 0;
  for (unsigned k = 20; k <= 22; k++) {
    size_t split = 0;
    Circuit c = {0};
    c.rows = (1u << k) - 1;
    c.variables = (1u << k) - 3 - 3*k - 20480;
    if (proof_length(k, &split) != full[k-20] || split != body[k-20] ||
        padding(&c) != k) return 0;
    c.variables++;
    if (padding(&c) != (k < 22 ? k+1 : 0)) return 0;
    c.variables--;
    c.rows++;
    if (padding(&c) != (k < 22 ? k+1 : 0)) return 0;
  }
  return proof_limit() == full[2];
}

int test_proximity(void) {
  return formats() && algebra() && tree();
}
