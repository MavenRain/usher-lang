#include "proof/field.h"
#include "proof/sponge.h"
#include <string.h>

/* An independent school product reduces every term. */
static K school(K a, K b) {
  K z = K_ZERO;
  for (unsigned i = 0; i < 8; i++)
    for (unsigned j = 0; j < 8; j++) {
      uint64_t v = (uint64_t)a.v[i] * b.v[j] % PRIME;
      if (i + j >= 8) v *= 31;
      z.v[(i+j)%8] = (uint32_t)((z.v[(i+j)%8] + v) % PRIME);
    }
  return z;
}

int test_field(void) {
  static const unsigned f[] = {2, 3, 5};
  K a[64], b[64];
  unsigned char bytes[32];
  if (fp_pow(31, (PRIME-1)/2) != PRIME-1) return 0;
  for (unsigned j = 0; j < 3; j++)
    if (fp_pow(31, (PRIME-1)/f[j]) == 1) return 0;
  for (unsigned i = 0; i < 64; i++) {
    for (unsigned j = 0; j < 8; j++)
      a[i].v[j] = i ? fp_pow(31, i * (137*j + 31)) : PRIME-1;
    K x;
    k_write(bytes, a[i]);
    if (!k_read(&x, bytes) || !k_equal(x, a[i])) return 0;
    put_le(bytes + (i%8)*4, PRIME, 4);
    if (k_read(&x, bytes)) return 0;
    for (unsigned j = 0; j <= i; j++) {
      K t = school(a[i], a[j]);
      if (!k_equal(t, k_mul(a[i], a[j])) ||
          !k_equal(k_sub(k_add(t, a[i]), a[i]), t)) return 0;
    }
  }
  for (uint32_t n = 1; n <= 64; n *= 2) {
    memcpy(b, a, n * sizeof *a);
    if (!fft(b, n, 31)) return 0;
    for (uint32_t i = 0; i < n; i++) {
      K x = K_ZERO, y = K_ZERO;
      x.v[0] = fp_mul(31, fp_pow(31, i*((PRIME-1)/n)));
      for (uint32_t j = n; j; j--) y = k_add(school(y, x), a[j-1]);
      if (!k_equal(y, b[i])) return 0;
    }
  }
  return 1;
}
