#include "cube/interval.h"
#include <string.h>

#define CLAUSE_LIMIT 128u
#define POS_BITS UINT64_C(0x5555555555555555)

void cube_alg(CubeAlg *g, Arena *arena, Diag *diag, const char *def) {
  g->arena = arena;
  g->diag = diag;
  g->def = def;
  g->fuel = 4000000u;
}

Form form_const(int one) {
  static const uint64_t empty_meet = 0;
  Form r;
  r.clauses = &empty_meet;
  r.n = one ? 1 : 0;
  return r;
}

static Form limit(CubeAlg *g) {
  diag_fail(g->diag, "CUBE_LIMIT", g->def, "interval normalization exceeded its budget");
  return form_const(0);
}

static Form finish(CubeAlg *g, const uint64_t *xs, unsigned n) {
  Form f;
  uint64_t *copy;
  if (!n || (n == 1 && !xs[0])) return form_const(n != 0);
  copy = arena_alloc(g->arena, n * sizeof *copy);
  if (!copy) return limit(g);
  memcpy(copy, xs, n * sizeof *copy);
  f.clauses = copy;
  f.n = n;
  return f;
}

/* Absorption leaves the unique antichain of minimal clauses. No pair
   generator cancels another. Only face assignments can contradict. */
static int insert(CubeAlg *g, uint64_t *xs, unsigned *n, uint64_t term) {
  unsigned i, kept = 0;
  if (g->fuel <= *n) return 0;
  g->fuel -= *n + 1;
  for (i = 0; i < *n; i++) if ((term & xs[i]) == xs[i]) return 1;
  for (i = 0; i < *n; i++) if ((term & xs[i]) != term) xs[kept++] = xs[i];
  if (kept == CLAUSE_LIMIT) return 0;
  i = kept;
  while (i && xs[i-1] > term) {
    xs[i] = xs[i-1];
    i--;
  }
  xs[i] = term;
  *n = kept + 1;
  return 1;
}

int form_eq(Form a, Form b) {
  return a.n == b.n && (!a.n || !memcmp(a.clauses, b.clauses, a.n * sizeof(uint64_t)));
}

Form form_or(CubeAlg *g, Form a, Form b) {
  unsigned i, n = a.n;
  uint64_t xs[CLAUSE_LIMIT];
  if (g->diag->set || n > CLAUSE_LIMIT || b.n > CLAUSE_LIMIT) return limit(g);
  if (!a.n) return b;
  if (!b.n) return a;
  memcpy(xs, a.clauses, n * sizeof *xs);
  for (i = 0; i < b.n; i++) if (!insert(g, xs, &n, b.clauses[i])) return limit(g);
  return finish(g, xs, n);
}

static Form product(CubeAlg *g, Form a, Form b, int faces) {
  unsigned i, j, n = 0;
  uint64_t xs[CLAUSE_LIMIT];
  if (g->diag->set || a.n > CLAUSE_LIMIT || b.n > CLAUSE_LIMIT) return limit(g);
  for (i = 0; i < a.n; i++) for (j = 0; j < b.n; j++) {
    uint64_t c = a.clauses[i] | b.clauses[j];
    if (faces && (c & (c >> 1) & POS_BITS)) continue;
    if (!insert(g, xs, &n, c)) return limit(g);
  }
  return finish(g, xs, n);
}

Form form_and(CubeAlg *g, Form a, Form b) { return product(g, a, b, 0); }
Form face_and(CubeAlg *g, Form a, Form b) { return product(g, a, b, 1); }

PairDim dim_end(CubeAlg *g, int one) {
  PairDim d;
  (void)g;
  d.pos = form_const(one);
  d.neg = form_const(!one);
  return d;
}

PairDim dim_var(CubeAlg *g, unsigned slot) {
  uint64_t bit;
  PairDim d;
  if (slot >= CUBE_VARS) {
    limit(g);
    return dim_end(g, 0);
  }
  bit = UINT64_C(1) << (2 * slot);
  d.pos = finish(g, &bit, 1);
  bit <<= 1;
  d.neg = finish(g, &bit, 1);
  return d;
}

int dim_eq(PairDim x, PairDim y) { return form_eq(x.pos, y.pos) && form_eq(x.neg, y.neg); }

PairDim dim_swap(PairDim x) {
  PairDim d = {x.neg, x.pos};
  return d;
}

PairDim dim_meet(CubeAlg *g, PairDim x, PairDim y) {
  PairDim d;
  d.pos = form_and(g, x.pos, y.pos);
  d.neg = form_or(g, x.neg, y.neg);
  return d;
}

PairDim dim_join(CubeAlg *g, PairDim x, PairDim y) {
  PairDim d;
  d.pos = form_or(g, x.pos, y.pos);
  d.neg = form_and(g, x.neg, y.neg);
  return d;
}

/* Look up each old atom once. Images live in the new context and are
   never visited again during this substitution. */
static Form replace(CubeAlg *g, Form f, const PairDim *map, unsigned count) {
  unsigned i, j;
  Form r = form_const(0);
  for (i = 0; i < f.n; i++) {
    uint64_t c = f.clauses[i], rest = c;
    Form a = form_const(1);
    for (j = 0; j < count; j++) {
      uint64_t bit = UINT64_C(1) << (2 * j);
      if (c & bit) a = form_and(g, a, map[j].pos);
      if (c & (bit << 1)) a = form_and(g, a, map[j].neg);
      rest &= ~(bit | (bit << 1));
    }
    if (rest) a = form_and(g, a, finish(g, &rest, 1));
    r = form_or(g, r, a);
  }
  return r;
}

PairDim dim_sub(CubeAlg *g, PairDim x, const PairDim *map, unsigned count) {
  PairDim d;
  if (count > CUBE_VARS || (count && !map)) {
    limit(g);
    return dim_end(g, 0);
  }
  d.pos = replace(g, x.pos, map, count);
  d.neg = replace(g, x.neg, map, count);
  return d;
}

int dim_path(PairDim x) {
  unsigned i;
  for (i = 0; i < x.pos.n; i++) if (x.pos.clauses[i] & ~POS_BITS) return 0;
  return 1;
}

/* A positive meet is one when all its components are one. It is zero
   when any component is zero. Use the dual rules for a join. */
Form dim_face(CubeAlg *g, PairDim x, int one) {
  unsigned i, j;
  Form r = form_const(!one);
  if (!dim_path(x)) {
    diag_fail(g->diag, "CUBE_VARIANCE", g->def, "a path face depends on the second coordinate");
    return form_const(0);
  }
  for (i = 0; i < x.pos.n; i++) {
    uint64_t c = x.pos.clauses[i];
    if (one) {
      uint64_t side = c << 1;
      r = form_or(g, r, finish(g, &side, 1));
    } else {
      Form any = form_const(0);
      for (j = 0; j < CUBE_VARS; j++) {
        uint64_t bit = UINT64_C(1) << (2 * j);
        if (c & bit) any = form_or(g, any, finish(g, &bit, 1));
      }
      r = face_and(g, r, any);
    }
  }
  return r;
}
