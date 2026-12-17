#include "cube/score.h"

/* Base 2^32, least significant limb first. Each inner sum is bounded
   by (B-1)^2 + 2(B-1) = B^2-1. The next high limb starts empty. */
typedef struct { uint32_t word[4]; } Wide;

static Wide multiply(uint64_t x, uint64_t y) {
  Wide z = {{0}};
  uint32_t a[] = {(uint32_t)x, (uint32_t)(x >> 32)};
  uint32_t b[] = {(uint32_t)y, (uint32_t)(y >> 32)};
  for (size_t i = 0; i < 2; i++) {
    uint64_t carry = 0;
    for (size_t j = 0; j < 2; j++) {
      uint64_t sum = (uint64_t)a[i] * b[j] + z.word[i+j] + carry;
      z.word[i+j] = (uint32_t)sum;
      carry = sum >> 32;
    }
    z.word[i+2] = (uint32_t)carry;
  }
  return z;
}

static int compare(Wide x, Wide y) {
  for (size_t i = 4; i; i--) {
    if (x.word[i-1] > y.word[i-1]) return 1;
    if (x.word[i-1] < y.word[i-1]) return -1;
  }
  return 0;
}

static int64_t signed_coordinate(uint16_t word) {
  return word < 32768 ? (int64_t)word : (int64_t)word - 65536;
}

int q15_similarity(const uint16_t *q, size_t nq, const uint16_t *d, size_t nd, int *out) {
  int64_t p = 0;
  uint64_t u = 0, v = 0;
  if (!q || !d || !out || !nq || nq > Q15_LIMIT || nq != nd) return 0;
  for (size_t i = 0; i < nq; i++) {
    int64_t x = signed_coordinate(q[i]), y = signed_coordinate(d[i]);
    p += x * y;
    u += (uint64_t)(x * x);
    v += (uint64_t)(y * y);
  }
  if (!u || !v) return 0;

  /* Each partial sum has magnitude at most 2^42. All scaled
     factors fit in 57 bits. Compare A^2 with (U*k)*(V*k). */
  uint64_t a = (uint64_t)(p < 0 ? -p : p) * Q15_SCALE;
  Wide square = multiply(a, a);
  int lo = 0, hi = Q15_SCALE + 1;
  while (hi - lo > 1) {
    int k = (lo + hi) / 2;
    if (compare(square, multiply(u * k, v * k)) >= 0) lo = k;
    else hi = k;
  }
  if (lo < Q15_SCALE) {
    uint64_t middle = 2 * lo + 1;
    int side = compare(multiply(2 * a, 2 * a), multiply(u * middle, v * middle));
    if (side > 0 || (!side && (lo & 1))) lo++;
  }
  *out = p < 0 ? -lo : lo;
  return 1;
}
