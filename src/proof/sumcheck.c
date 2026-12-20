/* A masked cubic sumcheck reduces the entire rank-one system to
   a single linear query on the committed coefficient vector. */
#include "proof/protocol.h"
#include <stdlib.h>

typedef struct {
  K *a, *b, *c, *h;
} Tables;

static void clear_tables(Tables *v) {
  free(v->a);
  free(v->b);
  free(v->c);
  free(v->h);
}

static int populate(Tables *v, const Circuit *c, uint32_t n, K r, const K *w) {
  v->a = calloc(n, sizeof *v->a);
  v->b = calloc(n, sizeof *v->b);
  v->c = calloc(n, sizeof *v->c);
  v->h = calloc(n, sizeof *v->h);
  if (!v->a || !v->b || !v->c || !v->h) return 0;
  K power = K_ONE;
  for (uint32_t i = 0; i < n-1; i++) {
    if (i < c->rows) {
      uint32_t terms[3];
      circuit_values(c, i, terms);
      v->a[i].v[0] = terms[0];
      v->b[i].v[0] = terms[1];
      v->c[i].v[0] = terms[2];
    }
    v->h[i] = power;
    power = k_mul(power, r);
  }
  /* Independent masks at the last row. Its weight is always zero. */
  v->a[n-1] = w[c->variables];
  v->b[n-1] = w[c->variables+1];
  v->c[n-1] = w[c->variables+2];
  return 1;
}

/* At step j the private polynomial adds u(1-2X) + v(X^2-X) +
   w(X^3-X). Each basis polynomial sums to zero on {0,1}. */
static void basis(K x, K result[3]) {
  K square = k_mul(x, x);
  result[0] = k_sub(K_ONE, k_add(x, x));
  result[1] = k_sub(square, x);
  result[2] = k_sub(k_mul(square, x), x);
}

static void cubic(const Tables *v, uint32_t n, const K *mask, K prior, K out[3]) {
  out[0] = k_scale(k_add(prior, mask[0]), n/2);
  out[1] = k_scale(mask[1], n/2);
  out[2] = k_scale(mask[2], n/2);
  for (uint32_t i = 0; i < n; i += 2) {
    K a = v->a[i], b = v->b[i], c = v->c[i], h = v->h[i];
    K da = k_sub(v->a[i+1], a), db = k_sub(v->b[i+1], b);
    K dc = k_sub(v->c[i+1], c), dh = k_sub(v->h[i+1], h);
    K p0 = k_sub(k_mul(a, b), c);
    K p1 = k_sub(k_add(k_mul(a, db), k_mul(b, da)), dc);
    K p2 = k_mul(da, db);
    out[0] = k_add(out[0], k_mul(h, p0));
    out[1] = k_add(out[1], k_add(k_mul(h, p2), k_mul(dh, p1)));
    out[2] = k_add(out[2], k_mul(dh, p2));
  }
}

static void fix_variable(K *table, uint32_t n, K x) {
  for (uint32_t i = 0; i < n/2; i++) table[i] = k_mix(table[2*i], table[2*i+1], x);
}

static K next_claim(const K v[3], K prior, K x) {
  K linear = k_sub(k_sub(prior, k_add(v[0], v[0])), k_add(v[1], v[2]));
  K quadratic = k_add(v[1], k_mul(x, v[2]));
  return k_add(v[0], k_mul(x, k_add(linear, k_mul(x, quadratic))));
}

/* Multilinear extension of (1,r,...,r^(N-2),0). */
static K weight_at(K r, const K *point, uint32_t k) {
  K value = K_ONE, last = K_ONE;
  for (uint32_t j = 0; j < k; j++) {
    value = k_mul(value, k_mix(K_ONE, r, point[j]));
    last = k_mul(last, k_mul(point[j], r));
    r = k_mul(r, r);
  }
  return k_sub(value, last);
}

static int reduce_rows(Transcript *t, const Circuit *c, const K *w,
                       uint32_t k, Tables *v, K *point, K eval[4]) {
  uint32_t n = 1u << k;
  K r = challenge(t, WEIGHT), claim = K_ZERO, prior = K_ZERO;
  if (t->random && !populate(v, c, n, r, w)) return 0;
  for (uint32_t j = 0; j < k; j++) {
    K out[3];
    if (t->random) cubic(v, n, w + c->variables + 3 + 3*j, prior, out);
    for (unsigned i = 0; i < 3; i++) if (!element(t, &out[i])) return 0;
    K x = challenge(t, SUM);
    point[j] = x;
    claim = next_claim(out, claim, x);
    if (t->random) {
      K coeff[3];
      basis(x, coeff);
      prior = k_add(prior, k_dot(w + c->variables + 3 + 3*j, coeff, 3));
      fix_variable(v->a, n, x);
      fix_variable(v->b, n, x);
      fix_variable(v->c, n, x);
      fix_variable(v->h, n, x);
    }
    n /= 2;
  }
  if (t->random) {
    eval[0] = v->a[0];
    eval[1] = v->b[0];
    eval[2] = v->c[0];
  }
  for (unsigned i = 0; i < 3; i++) if (!element(t, eval + i)) return 0;
  K error = k_sub(k_mul(eval[0], eval[1]), eval[2]);
  eval[3] = k_sub(claim, k_mul(weight_at(r, point, k), error));
  return !t->random || k_equal(eval[3], prior);
}

static K scale_by(K x, int32_t coefficient) {
  if (coefficient == 1) return x;
  if (coefficient == -1) return k_sub(K_ZERO, x);
  uint32_t n = coefficient < 0 ? PRIME - (uint32_t)(-coefficient) : (uint32_t)coefficient;
  return k_scale(x, n);
}

/* Transpose the sparse forms at the fixed multilinear point. Move
   slot-zero constants to the right. No weight touches a tail mask. */
static int pullback(const Circuit *c, K *weight, const K *point, uint32_t k,
                    const K eval[4], K tau, K *claim) {
  uint32_t n = 1u << k;
  K *chi = malloc(n * sizeof *chi);
  if (!chi) return 0;
  chi[0] = K_ONE;
  for (uint32_t j = 0; j < k; j++) {
    uint32_t offset = 1u << j;
    for (uint32_t i = 0; i < offset; i++) {
      chi[i+offset] = k_mul(chi[i], point[j]);
      chi[i] = k_sub(chi[i], chi[i+offset]);
    }
  }
  *claim = k_eval(eval, 4, tau);
  uint32_t next = 0;
  for (uint32_t i = 0; i < c->rows; i++) {
    K factor = chi[i];
    for (unsigned j = 0; j < 3; j++) {
      for (; next < c->end[3*i+j]; next++) {
        const Coefficient *term = c->matrix + next;
        K value = scale_by(factor, term->factor);
        if (!term->slot) *claim = k_sub(*claim, value);
        else {
          K *slot = weight + (term->slot-1);
          *slot = k_add(*slot, value);
        }
      }
      if (j < 2) factor = k_mul(factor, tau);
    }
  }
  K power = K_ONE;
  for (unsigned i = 0; i < 3; i++) {
    weight[c->variables+i] = k_mul(power, chi[n-1]);
    power = k_mul(power, tau);
  }
  free(chi);
  for (uint32_t i = 0; i < k; i++) {
    K coeff[3];
    basis(point[i], coeff);
    for (unsigned j = 0; j < 3; j++)
      weight[c->variables + 3 + 3*i + j] = k_mul(power, coeff[j]);
  }
  return 1;
}

int argue(Transcript *t, const Circuit *c, uint32_t k) {
  Tables v = {0};
  Oracle o = {0};
  K *weight = NULL, *w = NULL, *pad = NULL;
  K claim, x[MAX_LOG], eval[4], masked, tau, s;
  int ok = 0;
  uint32_t n = 1u << k;
  if (t->random) {
    w = calloc(n, sizeof *w);
    pad = malloc(n * sizeof *pad);
    if (!w || !pad) goto done;
    for (uint32_t i = 0; i < c->variables; i++) w[i].v[0] = c->values[i];
    if (!coins(t->random, w + c->variables, n - c->variables) ||
        !coins(t->random, pad, n)) goto done;
  }
  if (!commit_tree(t, &o, 0, w, pad, n, 2*n)) goto done;
  int reduced = reduce_rows(t, c, w, k, &v, x, eval);
  clear_tables(&v);
  if (!reduced) goto done;
  tau = challenge(t, BATCH);
  weight = calloc(n, sizeof *weight);
  if (!weight || !pullback(c, weight, x, k, eval, tau, &claim)) goto done;
  if (t->random) masked = k_dot(pad, weight, n);
  if (!element(t, &masked)) goto done;
  s = challenge(t, COMBINE);
  claim = k_add(masked, k_mul(s, claim));
  if (t->random) {
    for (uint32_t i = 0; i < n; i++) pad[i] = k_add(pad[i], k_mul(s, w[i]));
    free(w);
    w = NULL;
  }
  ok = whir(t, &o, pad, weight, n, claim, s);
done:
  release_tree(&o);
  free(weight);
  free(pad);
  free(w);
  return ok;
}
