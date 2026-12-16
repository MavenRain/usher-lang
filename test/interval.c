/* These are tests of the actual substitution and face operations. */
#include "cube/interval.h"
#include <stdio.h>

static int regression(CubeAlg *g) {
  PairDim x = dim_var(g, 0), y = dim_var(g, 1), z = dim_var(g, 2);
  PairDim first[2], again[2], got, want;
  PairDim zero = dim_end(g, 0), one = dim_end(g, 1);
  /* Open valuations only. They are absent from the term grammar. */
  PairDim m0 = {x.pos, zero.pos}, m1 = {x.pos, one.pos};
  if (dim_eq(m0, m1) || !form_eq(m0.pos, m1.pos) ||
      form_eq(dim_swap(m0).pos, dim_swap(m1).pos)) return 0;
  if (!form_eq(dim_face(g, m0, 0), dim_face(g, m1, 0)) ||
      !form_eq(dim_face(g, m0, 1), dim_face(g, m1, 1))) return 0;
  if (!dim_eq(dim_swap(dim_swap(x)), x) || dim_eq(dim_meet(g, x, dim_swap(x)), zero)) return 0;
  if (!dim_path(x) || dim_path(dim_swap(x)) || !dim_path(dim_swap(dim_swap(x)))) return 0;
  first[0] = dim_join(g, x, y);
  first[1] = dim_swap(x);
  got = dim_sub(g, dim_meet(g, x, y), first, 2);
  want.pos = form_and(g, form_or(g, x.pos, y.pos), x.neg);
  want.neg = form_or(g, form_and(g, x.neg, y.neg), x.pos);
  if (!dim_eq(got, want) || dim_path(got)) return 0;
  again[0] = dim_swap(y);
  again[1] = x;
  got = dim_sub(g, dim_join(g, got, z), again, 2);
  want = dim_join(g, dim_meet(g, dim_join(g, dim_swap(y), x), y), z);
  if (!dim_eq(got, want)) return 0;
  if (!form_eq(dim_face(g, dim_join(g, x, y), 0),
               face_and(g, dim_face(g, x, 0), dim_face(g, y, 0)))) return 0;
  if (face_and(g, dim_face(g, x, 0), dim_face(g, x, 1)).n != 0) return 0;
  return !g->diag->set;
}

int main(void) {
  Arena arena;
  Diag d;
  CubeAlg g;
  int ok;
  arena_init(&arena, (size_t)1 << 24);
  diag_init(&d);
  cube_alg(&g, &arena, &d, "interval");
  ok = regression(&g);
  if (!ok) {
    fputs("interval regression failed\n", stderr);
    if (d.set) diag_print(&d, stderr);
  } else puts("interval regressions: passed");
  arena_release(&arena);
  return !ok;
}
