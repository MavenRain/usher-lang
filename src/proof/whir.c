/* WHIR in the unique decoding regime. The committed vector is
   the coefficient table. The second table describes a linear test.
   Fold four variables before each change of evaluation domain. */
#include "proof/protocol.h"
#include <stdlib.h>

static int dot_round(Transcript *t, K *table, K *weight, uint32_t n,
                     K *claim, K *z) {
  K constant = K_ZERO, square = K_ZERO;
  if (t->random) {
    for (uint32_t i = 0; i < n; i += 2) {
      K a = table[i], b = weight[i];
      K da = k_sub(table[i+1], a), db = k_sub(weight[i+1], b);
      constant = k_add(constant, k_mul(a, b));
      square = k_add(square, k_mul(da, db));
    }
  }
  if (!element(t, &constant) || !element(t, &square)) return 0;
  *z = challenge(t, FOLD);
  K linear = k_sub(k_sub(*claim, k_add(constant, constant)), square);
  *claim = k_add(constant, k_mul(*z, k_add(linear, k_mul(*z, square))));
  for (uint32_t i = 0; i < n/2; i++) {
    weight[i] = k_mix(weight[2*i], weight[2*i+1], *z);
    if (t->random) table[i] = k_mix(table[2*i], table[2*i+1], *z);
  }
  return 1;
}

/* The block has values at x times the 16th roots of unity. Each
   layer recovers even and odd polynomials on the squared domain. */
K fold_block(K data[BLOCK], uint32_t x, const K point[FOLDS]) {
  const uint32_t half = (PRIME+1)/2;
  uint32_t inv = fp_pow(x, PRIME-2);
  uint32_t step = fp_pow(31, (PRIME-1) - (PRIME-1)/BLOCK);
  for (unsigned j = 0; j < FOLDS; j++) {
    unsigned width = BLOCK >> (j+1);
    uint32_t factor = fp_mul(half, inv);
    for (unsigned i = 0; i < width; i++) {
      K a = data[i], b = data[width+i];
      K even = k_scale(k_add(a, b), half);
      K odd = k_scale(k_sub(a, b), factor);
      data[i] = k_mix(even, odd, point[j]);
      factor = fp_mul(factor, step);
    }
    step = fp_mul(step, step);
    inv = fp_mul(inv, inv);
  }
  return data[0];
}

static int reads(Transcript *t, const Oracle *o, K combine, const K z[FOLDS],
                 const K *final, uint32_t n, uint32_t *indices, K *answers) {
  uint32_t omega = fp_pow(31, (PRIME-1)/(o->leaves*BLOCK));
  locations(t, indices, o->leaves);
  for (uint32_t i = 0; i < queries(o->leaves); i++) {
    K data[BLOCK];
    if (!read_block(t, o, indices[i], combine, data)) return 0;
    uint32_t x = fp_mul(31, fp_pow(omega, indices[i]));
    K folded = fold_block(data, x, z);
    if (final) {
      K at = K_ZERO;
      at.v[0] = fp_pow(x, BLOCK);
      if (!k_equal(k_eval(final, n, at), folded)) return 0;
    } else {
      answers[i] = folded;
      if (!element(t, &answers[i]) || !k_equal(answers[i], folded)) return 0;
    }
  }
  return 1;
}

/* Add the evaluations at u and all queried points to the carried
   identity, in that order. The transpose for old points is a Fourier
   transform of sparse weights. Repeated positions accumulate. */
int shift_weights(K *weight, K *claim, uint32_t n, uint32_t leaves,
                  K u, K outside, const uint32_t *indices, const K *answers, K z) {
  K *sparse = calloc(leaves, sizeof *sparse);
  if (!sparse) return 0;
  K power = k_mul(z, z);
  *claim = k_add(*claim, k_mul(z, outside));
  for (uint32_t i = 0; i < queries(leaves); i++) {
    uint32_t j = indices[i];
    sparse[j] = k_add(sparse[j], power);
    *claim = k_add(*claim, k_mul(answers[i], power));
    power = k_mul(power, z);
  }
  if (!fft(sparse, leaves, 1)) {
    free(sparse);
    return 0;
  }
  uint32_t shift = fp_pow(31, BLOCK), scale = 1;
  power = z;
  for (uint32_t i = 0; i < n; i++) {
    weight[i] = k_add(weight[i], k_add(power, k_scale(sparse[i], scale)));
    power = k_mul(power, u);
    scale = fp_mul(scale, shift);
  }
  free(sparse);
  return 1;
}

int whir(Transcript *t, Oracle *o, K *table, K *weights, uint32_t n,
         K claim, K combine) {
  uint32_t indices[QUERIES], m = 2*n;
  K z[FOLDS], answers[QUERIES], final[TERMINAL];
  for (uint32_t stage = 0; stage < STAGES; stage++) {
    for (unsigned j = 0; j < FOLDS; j++) {
      if (!dot_round(t, table, weights, n, &claim, &z[j])) return 0;
      n /= 2;
    }
    if (stage + 1 == STAGES) {
      if (n > TERMINAL) return 0;
      for (uint32_t j = 0; j < n; j++) {
        if (t->random) final[j] = table[j];
        if (!element(t, &final[j])) return 0;
      }
      return k_equal(k_dot(final, weights, n), claim) &&
             reads(t, o, combine, z, final, n, indices, NULL);
    }

    /* Fix the re-encoding first, then the outside evaluation, then
       the old block samples. Only then draw the batching challenge. */
    Oracle next;
    K outside = K_ZERO;
    m /= BLOCK/2;
    if (!commit_tree(t, &next, stage + 1, table, NULL, n, m)) {
      release_tree(&next);
      return 0;
    }
    K u = challenge(t, OUTSIDE);
    if (t->random) outside = k_eval(table, n, u);
    if (!element(t, &outside) || !reads(t, o, combine, z, NULL, n, indices, answers) ||
        !shift_weights(weights, &claim, n, o->leaves, u, outside, indices, answers,
                       challenge(t, SHIFT))) {
      release_tree(&next);
      return 0;
    }
    release_tree(o);
    *o = next;
  }
  return 0;
}
