#ifndef USHER_INTERVAL_H
#define USHER_INTERVAL_H

#include "front/base.h"

/* A join of meets. Each clause is a set of generators. */
typedef struct {
  const uint64_t *clauses;
  unsigned n;
} Form;

typedef struct {
  Form pos, neg;
} PairDim;

typedef struct {
  Arena *arena;
  Diag *diag;
  const char *def;
  unsigned fuel;
} CubeAlg;

#define CUBE_VARS 32u

void cube_alg(CubeAlg *g, Arena *arena, Diag *diag, const char *def);
Form form_const(int one);
Form form_or(CubeAlg *g, Form a, Form b);
Form form_and(CubeAlg *g, Form a, Form b);
int form_eq(Form a, Form b);
Form face_and(CubeAlg *g, Form a, Form b);
PairDim dim_var(CubeAlg *g, unsigned slot);
PairDim dim_end(CubeAlg *g, int one);
PairDim dim_swap(PairDim x);
PairDim dim_meet(CubeAlg *g, PairDim x, PairDim y);
PairDim dim_join(CubeAlg *g, PairDim x, PairDim y);
PairDim dim_sub(CubeAlg *g, PairDim x, const PairDim *map, unsigned count);
int dim_eq(PairDim x, PairDim y);
int dim_path(PairDim x);
Form dim_face(CubeAlg *g, PairDim x, int one);

#endif
