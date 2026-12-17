#ifndef USHER_CUBE_TERM_H
#define USHER_CUBE_TERM_H

#include "cube/interval.h"
#include "cube/kernel.h"

/* Bound names are fresh nodes, never source strings. A binder stores
   the variable in a and its scope in b. All other children are ordinary
   arguments. Families and partial lines are lambda terms. */
typedef enum {
  K_BAD, K_KIND, K_U, K_VAR, K_PI, K_LAM, K_APP, K_SIGMA,
  K_NAT, K_NUMBER, K_UNIT, K_STAR, K_FLAG, K_YES, K_NO,
  K_DIM, K_ZERO, K_ONE, K_MEET, K_JOIN, K_SWAP, K_DEQ,
  K_FACE, K_BOT, K_TOP, K_AT0, K_AT1, K_CAP, K_CUP, K_FEQ, K_SAME,
  K_PATH, K_LINE, K_AT, K_COMP, K_SEGMENT, K_TUBE,
  K_PAIR, K_FST, K_SND, K_SUM, K_INL, K_INR, K_CASE, K_SELECT,
  K_TRUNC, K_INC, K_SQUASH, K_REC, K_GLUE, K_GLUE_VAL, K_UNGLUE,
  K_AFF, K_ONCE, K_TICKET, K_GUARD, K_REQUIRE, K_DATA_TYPE,
  K_USE_TYPE, K_DATA, K_USE, K_FAILURE, K_ACT,
  K_LIST, K_NIL, K_CONS, K_FOLD, K_FIN, K_CODE, K_TABLE, K_ARM,
  K_NAT_EQ, K_NAT_LE, K_NAT_SUB, K_CHECK_ADD, K_CHECK_FIN, K_INDEX, K_DECIDE,
  K_VECTOR, K_VALUES, K_ENCODED, K_VALID, K_WORDS, K_DECODE,
  K_COORDS, K_WORD_AT, K_SCORE, K_BYTE_COUNT, K_MAX,
  K_BOOK_TYPE, K_BOOK, K_ISSUED, K_NONCE, K_PIN,
  K_NEXT_USE, K_SPENT, K_USE_INDEX, K_PIN_OF, K_PINS, K_ISSUE_CUT, K_ISSUED_AT
} Tag;

typedef struct Node Node;
struct Node {
  Tag tag;
  unsigned serial;
  uint64_t number;
  Node *ty, *a, *b, *c, *d;
  uint64_t support, newest, generation;
  const uint64_t *free_ids;
  Node *image, *normal;
};

typedef struct Binding Binding;
struct Binding {
  const char *name;
  Node *value;
  uint64_t bit;
  Binding *next;
};

typedef struct {
  Node *a, *b, *context;
  int eta;
} Conversion;

typedef struct {
  Node *term, *var, *arg, *context, *result;
} Substitution;

typedef struct CubeKernel K;
struct CubeKernel {
  Machine *m;
  CubeAlg alg;
  Binding *locals, *globals;
  Node error;
  Node *kind, *u[4], *dim, *face, *zero, *one, *top, *bot;
  Node *nat, *unit, *flag;
  Node *aff[4], *target, *data, *use, *failure;
  Node *events, *ledger, *rows, *route, *pin;
  Node *assume;
  unsigned fuel, depth;
  uint64_t serial, generation;
  uint64_t live, used, touched;
  unsigned erased, spec;
  unsigned nodes;
  Conversion recent[2048];
  Substitution applied[2048];
};

typedef struct {
  Node *names[CUBE_VARS];
  unsigned n;
} World;

typedef struct {
  const char *name;
  unsigned count;
  const Term *arg[32];
} Spine;

int good(K *k);
int enter_cube(K *k);
Node *fail(K *k, const char *code, const char *message);
Node *node(K *k, Tag tag, Node *ty, Node *a, Node *b, Node *c, Node *d);
Node *uni(K *k, unsigned level);
Node *var(K *k, Node *type);
Node *pi(K *k, Node *x, Node *body);
Node *lam(K *k, Node *x, Node *body);
Node *app(K *k, Node *fn, Node *arg);
Node *inst(K *k, Node *t, Node *x, Node *value);
Node *head(K *k, Node *n);
int equal(K *k, Node *a, Node *b);
int restrictions(K *k, Node *face, Node *a, Node *b, int (*test)(K *, Node *, Node *));
int under(K *k, Node *face, Node *a, Node *b);
int positive(K *k, Node *n);
PairDim dimension(K *k, World *w, Node *n);
Form faces(K *k, World *w, Node *n);
Node *path_type(K *k, Node *family, Node *a, Node *b);
Node *path_at(K *k, Node *p, Node *dim);
Node *constant_line(K *k, Node *v);
Node *line(K *k, Node *p, Node *fn);
Node *as_type(K *k, const Term *t);
Node *elab(K *k, const Term *t, Node *hint);
Node *bind_body(K *k, const Term *t, Node *x, Node *hint, int type);
Node *bind_line(K *k, const Term *t, Node *x, Node *hint);
int named(const Spine *s, const char *name);
int arity(K *k, const Spine *s, unsigned count);
int split_spine(K *k, const Term *t, Spine *s);
Node *motive(K *k, const Term *t);
Node *intersect(K *k, Node *a, Node *b);
Node *composition(K *k, Node *family, Node *base, Node *system, Node *from, Node *to);
Node *map_tubes(K *k, Node *box, Node *family, Tag op, Node *arg, Node *sides);
Node *kan_form(K *k, const Spine *s);
Node *kan_step(K *k, Node *n);
int same_system(K *k, Node *a, Node *b);
int depends(K *k, Node *n, Node *x);
int affine_family(K *k, Node *ty);
Node *logic_form(K *k, const Spine *s, Node *hint);
Node *logic_step(K *k, Node *n);
Node *target_type(K *k);
Node *data_form(K *k, const Spine *s, Node *hint);
Node *data_step(K *k, Node *n);
Node *embedding_form(K *k, const Spine *s);
Node *embedding_step(K *k, Node *n);
int charge_cube(K *k, unsigned work);
Node *projection(K *k, Node *v, int second);
Node *equivalence(K *k, Node *a, Node *b);
Node *equivalence_in(K *k, Node *a, Node *b, Node *u);
Node *glue_form(K *k, const Spine *s);
Node *glue_step(K *k, Node *n);
Node *glue_transport(K *k, Node *n, Node *body);
int affine(K *k, Node *ty);
Node *once(K *k, Node *x, Node *b);
Node *sort_of(K *k, Node *a, Node *b, Tag tag);
Node *affine_form(K *k, const Spine *s, Node *hint);
Node *observe_step(K *k, Node *n);
Node *authority_form(K *k, const Spine *s);
Node *authority_step(K *k, Node *n);

#endif
