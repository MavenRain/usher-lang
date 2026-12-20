#include "proof/field.h"
#include "proof/sponge.h"
#include <stdlib.h>

const K K_ZERO = {{0}}, K_ONE = {{1}};

static uint32_t plus(uint32_t x, uint32_t y) {
  uint32_t v = x + y;
  return v >= PRIME ? v - PRIME : v;
}

static uint32_t minus(uint32_t x, uint32_t y) {
  return x < y ? (x + PRIME) - y : x - y;
}

uint32_t fp_mul(uint32_t x, uint32_t y) {
  return (uint32_t)((uint64_t)x * y % PRIME);
}

uint32_t fp_pow(uint32_t x, uint32_t exponent) {
  uint32_t out = 1;
  while (exponent) {
    if (exponent & 1) out = fp_mul(out, x);
    exponent >>= 1;
    x = fp_mul(x, x);
  }
  return out;
}

int k_equal(K a, K b) {
  for (unsigned i = 0; i < 8; i++) if (a.v[i] != b.v[i]) return 0;
  return 1;
}

K k_add(K a, K b) {
  K r;
  for (unsigned i = 0; i < 8; i++) r.v[i] = plus(a.v[i], b.v[i]);
  return r;
}

K k_sub(K a, K b) {
  K r;
  for (unsigned i = 0; i < 8; i++) r.v[i] = minus(a.v[i], b.v[i]);
  return r;
}

K k_scale(K a, uint32_t scalar) {
  K r;
  for (unsigned i = 0; i < 8; i++) r.v[i] = fp_mul(a.v[i], scalar);
  return r;
}

K k_mul(K a, K b) {
  uint64_t t[16] = {0};
  K out;
  /* Four products and at most one reduced value fit in 64 bits. */
  for (unsigned i = 0; i < 8; i++) {
    for (unsigned j = 0; j < 8; j++) t[i+j] += (uint64_t)a.v[i] * b.v[j];
    if (i == 3)
      for (unsigned k = 4; k < 11; k++) t[k] %= PRIME;
  }
  for (unsigned k = 0; k < 8; k++)
    out.v[k] = (uint32_t)((t[k] % PRIME + 31*(t[k+8] % PRIME)) % PRIME);
  return out;
}

K k_mix(K a, K b, K x) {
  return k_add(a, k_mul(x, k_sub(b, a)));
}

K k_dot(const K *a, const K *b, uint32_t n) {
  K sum = K_ZERO;
  for (uint32_t i = 0; i < n; i++) sum = k_add(sum, k_mul(a[i], b[i]));
  return sum;
}

K k_eval(const K *a, uint32_t n, K x) {
  K sum = K_ZERO;
  while (n) sum = k_add(a[--n], k_mul(x, sum));
  return sum;
}

int k_read(K *a, const unsigned char *p) {
  for (unsigned i = 0; i < 8; i++, p += 4) {
    uint32_t x = (uint32_t)p[0] | (uint32_t)p[1] << 8 |
                 (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    if (x >= PRIME) return 0;
    a->v[i] = x;
  }
  return 1;
}

void k_write(unsigned char *p, K a) {
  for (unsigned i = 0; i < 8; i++) put_le(p + i*4, a.v[i], 4);
}

/* Evaluate coefficients a at shift * omega^i in natural order.
   The caller supplies a power-of-two length and any required padding. */
int fft(K *a, uint32_t n, uint32_t shift) {
  if (!n || n > 2*MAX_SIZE || (n & (n-1))) return 0;
  if (n == 1) return 1;
  uint32_t *roots = malloc(n/2 * sizeof *roots);
  if (!roots) return 0;
  uint32_t omega = fp_pow(31, (PRIME-1)/n);
  roots[0] = 1;
  for (uint32_t i = 1; i < n/2; i++) roots[i] = fp_mul(roots[i-1], omega);
  if (shift != 1) {
    uint32_t power = 1;
    for (uint32_t i = 0; i < n; i++) {
      a[i] = k_scale(a[i], power);
      power = fp_mul(power, shift);
    }
  }
  uint32_t j = 0;
  for (uint32_t i = 1; i < n; i++) {
    uint32_t bit = n >> 1;
    while (j & bit) {
      j ^= bit;
      bit >>= 1;
    }
    j |= bit;
    if (j > i) {
      K tmp = a[j];
      a[j] = a[i];
      a[i] = tmp;
    }
  }
  for (uint32_t width = 2; width <= n; width *= 2) {
    uint32_t half = width/2, stride = n/width;
    for (uint32_t off = 0; off < n; off += width) {
      for (uint32_t i = 0; i < half; i++) {
        K *l = a + off + i, *r = l + half;
        uint32_t w = roots[i*stride];
        for (unsigned k = 0; k < 8; k++) {
          uint32_t u = l->v[k], v = fp_mul(r->v[k], w);
          l->v[k] = plus(u, v);
          r->v[k] = minus(u, v);
        }
      }
    }
  }
  free(roots);
  return 1;
}
