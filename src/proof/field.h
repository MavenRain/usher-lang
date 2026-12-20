#ifndef USHER_PROOF_FIELD_H
#define USHER_PROOF_FIELD_H

#include "proof/circuit.h"

/* K = F_p[X]/(X^8 - 31), low coefficients first. */
typedef struct { uint32_t v[8]; } K;

extern const K K_ZERO, K_ONE;

uint32_t fp_mul(uint32_t x, uint32_t y);
uint32_t fp_pow(uint32_t x, uint32_t exponent);
int k_equal(K a, K b);
K k_add(K a, K b);
K k_sub(K a, K b);
K k_scale(K a, uint32_t scalar);
K k_mul(K a, K b);
K k_mix(K a, K b, K x);
K k_dot(const K *a, const K *b, uint32_t n);
K k_eval(const K *a, uint32_t n, K x);
int k_read(K *a, const unsigned char *p);
void k_write(unsigned char *p, K a);
int fft(K *a, uint32_t n, uint32_t shift);

#endif
