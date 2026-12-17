#include "cube/term.h"
#include <string.h>

int good(K *k) { return !k->m->diag->set; }

Node *fail(K *k, const char *code, const char *message) {
  diag_fail(k->m->diag, code, k->m->def, "%s", message);
  return &k->error;
}

int charge_cube(K *k, unsigned work) {
  if (!good(k)) return 0;
  if (work > k->fuel) {
    fail(k, "CUBE_LIMIT", "proof checking exceeded its step limit");
    return 0;
  }
  k->fuel -= work;
  return 1;
}

static int tick(K *k) { return charge_cube(k, 1); }

int enter_cube(K *k) {
  if (!tick(k)) return 0;
  if (k->depth >= 256) {
    fail(k, "CUBE_LIMIT", "proof checking exceeded its nesting limit");
    return 0;
  }
  k->depth++;
  return 1;
}

/* This filter can say "possibly used" too often. Only a definite miss
   skips a traversal. Include types as well as the visible children. */
static uint64_t bit(uint64_t id) { return UINT64_C(1) << (id % 64); }

static void include_node(Node *parent, Node *child) {
  if (!child) return;
  parent->support |= child->support;
  if (parent->newest < child->newest) parent->newest = child->newest;
}

static int binder(Tag tag) { return tag == K_PI || tag == K_LAM || tag == K_SIGMA || tag == K_ONCE; }

/* Track common dependent scopes exactly. False positives from the
   bit filter can otherwise copy large closed terms at each binder.
   Larger supports still use the conservative filter. */
#define EXACT_IDS 32

static void free_vars(K *k, Node *n) {
  int binds = binder(n->tag);
  Node *children[] = {n->ty, binds ? n->a->ty : n->a, n->b, n->c, n->d};
  uint64_t ids[EXACT_IDS + 1], *saved;
  unsigned i, count = 0;
  if (n->tag == K_VAR) ids[count++] = n->number;
  for (i = 0; i < 5; i++) {
    Node *c = children[i];
    const uint64_t *p;
    if (!c || !c->support) continue;
    if (!c->free_ids) return;
    for (p = c->free_ids; *p; p++) {
      unsigned j;
      if (i == 2 && binds && *p == n->a->number) continue;
      for (j = 0; j < count && ids[j] != *p; j++) {}
      if (j < count) continue;
      if (count == EXACT_IDS) return;
      ids[count++] = *p;
    }
  }
  n->support = n->newest = 0;
  if (!count) return;
  for (i = 0; i < count; i++) {
    n->support |= bit(ids[i]);
    if (ids[i] > n->newest) n->newest = ids[i];
  }
  ids[count] = 0;
  saved = arena_alloc(k->m->arena, (count + 1) * sizeof *saved);
  if (!saved) {
    fail(k, "OOM", "no room for free variables");
    return;
  }
  memcpy(saved, ids, (count + 1) * sizeof *saved);
  n->free_ids = saved;
}

static int possible(Node *n, uint64_t id) {
  const uint64_t *p;
  if (n->newest < id || !(n->support & bit(id))) return 0;
  if (!n->free_ids) return 1;
  for (p = n->free_ids; *p; p++) if (*p == id) return 1;
  return 0;
}

static void identity(K *k, Node *x, uint64_t id) {
  x->number = id;
  x->support |= bit(id);
  if (x->newest < id) x->newest = id;
  free_vars(k, x);
}

Node *node(K *k, Tag tag, Node *ty, Node *a, Node *b, Node *c, Node *d) {
  Node *n;
  if (!tick(k)) return &k->error;
  n = arena_alloc(k->m->arena, sizeof *n);
  if (!n) return fail(k, "OOM", "no room for a proof term");
  n->tag = tag;
  n->serial = ++k->nodes;
  n->ty = ty;
  n->a = a;
  n->b = b;
  n->c = c;
  n->d = d;
  include_node(n, ty);
  include_node(n, a);
  include_node(n, b);
  include_node(n, c);
  include_node(n, d);
  if (n->support && tag != K_VAR) free_vars(k, n);
  return n;
}

Node *var(K *k, Node *type) {
  Node *x = node(k, K_VAR, type, NULL, NULL, NULL, NULL);
  if (good(k)) identity(k, x, ++k->serial);
  return x;
}

Node *uni(K *k, unsigned level) {
  if (level >= 4) return fail(k, "CUBE_LEVEL", "universe level too large");
  return k->u[level];
}

Node *pi(K *k, Node *x, Node *body) {
  return node(k, K_PI, sort_of(k, x->ty, body, K_PI), x, body, NULL, NULL);
}

Node *lam(K *k, Node *x, Node *body) {
  if (!body || !body->ty) return fail(k, "CUBE_TYPE", "expected a typed term");
  return node(k, K_LAM, pi(k, x, body->ty), x, body, NULL, NULL);
}

typedef struct Image Image;
struct Image {
  Node *from, *to;
  const Image *rest;
  uint64_t generation;
};

static Node *substitute(K *k, Node *n, const Image *map);

/* Unknown consumers can use a supplied dimension function under a
   binder. Check its result there. Inspect neutral branches, pairs,
   projections and applications. When a variable is instantiated,
   sub_inner checks it again. Known lambdas expose their bodies instead. */
static int path_argument(K *k, Node *arg) {
  Node *ty, *v;
  int ok = 1;
  if (!arg || !arg->ty) return good(k);
  ty = head(k, arg->ty);
  if (ty == k->dim) return positive(k, arg);
  if (ty->ty != k->kind) return good(k);
  if (!enter_cube(k)) return 0;
  v = head(k, arg);
  if (v->tag == K_LAM) ok = path_argument(k, v->b);
  else if (v->tag == K_SELECT || v->tag == K_CASE)
    ok = path_argument(k, v->b) && path_argument(k, v->c);
  else if (v->tag == K_PAIR || v->tag == K_APP)
    ok = path_argument(k, v->a) && path_argument(k, v->b);
  else if (v->tag == K_FST || v->tag == K_SND || v->tag == K_INL || v->tag == K_INR)
    ok = path_argument(k, v->a);
  k->depth--;
  return ok && good(k);
}

/* The range of a simultaneous substitution is in the new context.
   Return an image as-is. Freshen a binder if its type changes or if
   it could capture a variable in the image. */
static Node *sub_inner(K *k, Node *n, const Image *map) {
  Node *ty, *a, *b, *c, *d, *res;
  const Image *p;
  if (!n || !map) return n;
  if (n->tag == K_VAR) {
    for (p = map; p; p = p->rest) if (p->from->number == n->number) return p->to;
    /* A free variable keeps its identity. Its dependent type is
       restricted too, including the endpoints of a neutral path. */
    if (!enter_cube(k)) return &k->error;
    ty = substitute(k, n->ty, map);
    k->depth--;
    if (ty == n->ty) return n;
    res = node(k, K_VAR, ty, NULL, NULL, NULL, NULL);
    if (good(k)) identity(k, res, n->number);
    return res;
  }
  if (!enter_cube(k)) return &k->error;
  ty = substitute(k, n->ty, map);
  if (binder(n->tag)) {
    Image bind;
    Node *domain = substitute(k, n->a->ty, map);
    for (p = map; p; p = p->rest)
      if (p->from->number == n->a->number || possible(p->to, n->a->number)) break;
    a = n->a;
    if (p || domain != a->ty) {
      a = var(k, domain);
      bind.from = n->a;
      bind.to = a;
      bind.rest = map;
      bind.generation = ++k->generation;
      b = substitute(k, n->b, &bind);
    } else b = substitute(k, n->b, map);
  } else {
    a = substitute(k, n->a, map);
    b = substitute(k, n->b, map);
  }
  c = substitute(k, n->c, map);
  d = substitute(k, n->d, map);
  res = ty == n->ty && a == n->a && b == n->b && c == n->c && d == n->d
      ? n : node(k, n->tag, ty, a, b, c, d);
  if (good(k) && res != n) {
    res->number = n->number;
    if (n->tag == K_AT) positive(k, b);
    if (n->tag == K_AT0 || n->tag == K_AT1) positive(k, a);
    /* Substitution may expose a lambda in a formerly neutral application.
       Check its actual body now, even if only its result type is needed.
       A pure pair operation can still receive a swapped dimension. */
    if (n->tag == K_APP && b && b->ty) {
      Node *bty = head(k, b->ty);
      if (bty == k->dim || bty->ty == k->kind) {
        Node *fn = head(k, a);
        if (fn->tag == K_LAM) res = inst(k, fn->b, fn->a, b);
        else path_argument(k, b);
      }
    }
    if (n->tag == K_COMP && c && affine_family(k, a->b))
      fail(k, "CUBE_AFFINE", "affine families permit transport only");
    if (n->tag == K_SEGMENT && positive(k, a)) positive(k, b);
    if (n->tag == K_SQUASH) positive(k, c);
  }
  k->depth--;
  return good(k) ? res : &k->error;
}

static Node *substitute(K *k, Node *n, const Image *map) {
  const Image *p;
  Node *r;
  if (!n || !map || !n->support) return n;
  for (p = map; p; p = p->rest) {
    uint64_t id = p->from->number;
    if (possible(n, id)) break;
  }
  if (!p) return n;
  /* Discard only leading bindings known absent from the whole node,
     including its type. Simultaneous substitution leaves images alone.
     Shared subterms can reuse the same cache entry under fresh binders. */
  map = p;
  if (n->generation == map->generation) return n->image;
  r = sub_inner(k, n, map);
  if (good(k)) {
    n->generation = map->generation;
    n->image = r;
  }
  return r;
}

Node *inst(K *k, Node *t, Node *x, Node *value) {
  if (!good(k)) return &k->error;
  if (!t || !possible(t, x->number)) return t;
  /* This is the whole single substitution. Never memoize the inner
     simultaneous map on just one of its bindings. */
  unsigned slot = (t->serial * 65599u + x->serial * 33u + value->serial) % 2048;
  Substitution *entry = &k->applied[slot];
  if (entry->term == t && entry->var == x && entry->arg == value &&
      entry->context == k->assume)
    return tick(k) ? entry->result : &k->error;
  Image map = {x, value, NULL, ++k->generation};
  Node *result = substitute(k, t, &map);
  if (good(k)) *entry = (Substitution){t, x, value, k->assume, result};
  return result;
}

Node *app(K *k, Node *fn, Node *arg) {
  Node *type = head(k, fn->ty);
  Node *f = head(k, fn);
  if (type->tag != K_PI && type->tag != K_ONCE)
    return fail(k, "CUBE_TYPE", "application requires a function");
  if (f->tag == K_LAM) return inst(k, f->b, f->a, arg);
  if (!path_argument(k, arg)) return &k->error;
  return node(k, K_APP, inst(k, type->b, type->a, arg), fn, arg, NULL, NULL);
}

static PairDim eval_dim(K *k, World *w, Node *t) {
  Node *n = head(k, t);
  PairDim a, b;
  unsigned i;
  if (n == k->zero || n == k->one) return dim_end(&k->alg, n == k->one);
  if (n->tag == K_VAR && n->ty == k->dim) {
    for (i = 0; i < w->n; i++) if (w->names[i]->number == n->number) return dim_var(&k->alg, i);
    if (w->n < CUBE_VARS) {
      w->names[w->n] = n;
      return dim_var(&k->alg, w->n++);
    }
    fail(k, "CUBE_LIMIT", "too many independent dimensions");
  } else if (n->tag == K_SWAP) {
    return dim_swap(dimension(k, w, n->a));
  } else if (n->tag == K_MEET || n->tag == K_JOIN) {
    a = dimension(k, w, n->a);
    b = dimension(k, w, n->b);
    return n->tag == K_MEET ? dim_meet(&k->alg, a, b) : dim_join(&k->alg, a, b);
  } else fail(k, "CUBE_DIM", "expected a generated pair expression");
  return dim_end(&k->alg, 0);
}

PairDim dimension(K *k, World *w, Node *n) {
  PairDim d;
  if (!enter_cube(k)) return dim_end(&k->alg, 0);
  d = eval_dim(k, w, n);
  k->depth--;
  return d;
}

int positive(K *k, Node *n) {
  World w = {0};
  PairDim d = dimension(k, &w, n);
  if (!dim_path(d)) fail(k, "CUBE_VARIANCE", "a path argument depends on a second coordinate");
  return good(k);
}

Form faces(K *k, World *w, Node *t) {
  Form a, b, result = form_const(0);
  Node *n;
  if (!enter_cube(k)) return result;
  n = head(k, t);
  if (n == k->top || n == k->bot) {
    result = form_const(n == k->top);
  } else if (n->tag == K_AT0 || n->tag == K_AT1) {
    result = dim_face(&k->alg, dimension(k, w, n->a), n->tag == K_AT1);
  } else if (n->tag == K_CAP || n->tag == K_CUP) {
    a = faces(k, w, n->a);
    b = faces(k, w, n->b);
    result = n->tag == K_CAP ? face_and(&k->alg, a, b) : form_or(&k->alg, a, b);
  } else fail(k, "CUBE_FACE", "expected an endpoint face formula");
  k->depth--;
  return result;
}

Node *path_type(K *k, Node *family, Node *a, Node *b) {
  Node *sort = head(k, family->ty);
  if (sort->tag != K_PI || head(k, sort->b)->tag != K_U)
    return fail(k, "CUBE_TYPE", "a path family must return ordinary types");
  return node(k, K_PATH, sort->b, family, a, b, NULL);
}

Node *line(K *k, Node *p, Node *fn) {
  return node(k, K_LINE, p, fn, NULL, NULL, NULL);
}

Node *constant_line(K *k, Node *v) {
  Node *i, *type;
  if (!v || !v->ty || !v->ty->ty || head(k, v->ty->ty)->tag != K_U)
    return fail(k, "CUBE_TYPE", "a path family must return ordinary types");
  i = var(k, k->dim);
  type = path_type(k, lam(k, i, v->ty), v, v);
  return line(k, type, lam(k, i, v));
}

Node *path_at(K *k, Node *p, Node *dim) {
  Node *type = head(k, p->ty);
  if (type->tag != K_PATH) return fail(k, "CUBE_TYPE", "at expects a path");
  if (!positive(k, dim)) return &k->error;
  return node(k, K_AT, app(k, type->a, dim), p, dim, NULL, NULL);
}

static Node *step(K *k, Node *n) {
  if (n->tag == K_DECODE || n->tag == K_COORDS || n->tag == K_WORD_AT ||
      n->tag == K_SCORE || n->tag == K_BYTE_COUNT || n->tag == K_MAX)
    return embedding_step(k, n);
  if (n->tag == K_TABLE || n->tag == K_FOLD || n->tag == K_INDEX ||
      n->tag == K_NAT_EQ || n->tag == K_NAT_LE || n->tag == K_NAT_SUB ||
      n->tag == K_CHECK_ADD || n->tag == K_CHECK_FIN || n->tag == K_DECIDE) return data_step(k, n);
  if (n->tag == K_DATA || n->tag == K_USE || n->tag == K_PINS || n->tag == K_ISSUE_CUT)
    return observe_step(k, n);
  if (n->tag == K_NEXT_USE || n->tag == K_SPENT || n->tag == K_USE_INDEX ||
      n->tag == K_PIN_OF || n->tag == K_ISSUED_AT)
    return authority_step(k, n);
  if (n->tag == K_COMP) return kan_step(k, n);
  if (n->tag == K_GLUE || n->tag == K_GLUE_VAL || n->tag == K_UNGLUE) return glue_step(k, n);
  if (n->tag == K_FST || n->tag == K_SND || n->tag == K_CASE || n->tag == K_SELECT ||
      n->tag == K_SQUASH || n->tag == K_REC) return logic_step(k, n);
  if (n->tag == K_APP) {
    Node *f = head(k, n->a);
    if (f->tag == K_LAM) return inst(k, f->b, f->a, n->b);
  } else if (n->tag == K_AT) {
    World w = {0};
    PairDim d = dimension(k, &w, n->b);
    Node *type = head(k, n->a->ty);
    Node *p;
    if (type->tag != K_PATH) return fail(k, "CUBE_TYPE", "lost path type");
    if (form_eq(d.pos, form_const(0))) return type->b;
    if (form_eq(d.pos, form_const(1))) return type->c;
    p = head(k, n->a);
    if (p->tag == K_LINE) return app(k, p->a, n->b);
  }
  return n;
}

Node *head(K *k, Node *n) {
  Node *before;
  Node *start = n;
  if (!n) return fail(k, "CUBE_TYPE", "missing proof term");
  if (n->normal && good(k)) return n->normal;
  if (!enter_cube(k)) return &k->error;
  do {
    before = n;
    n = step(k, before);
  } while (n != before && tick(k));
  k->depth--;
  if (good(k)) start->normal = n;
  return good(k) ? n : &k->error;
}

static int convert_mode(K *k, Node *a, Node *b, int eta);
static int convert(K *k, Node *a, Node *b) { return convert_mode(k, a, b, 1); }

/* A maximum is the union of its neutral leaves and its greatest
   known score. Each left leaf must be covered by a right leaf.
   Call ordinary conversion only below a pair of non-maximum heads. */
static int dominated(K *k, Node *a, Node *b) {
  int result;
  if (!enter_cube(k)) return 0;
  a = head(k, a);
  b = head(k, b);
  if (!good(k)) result = 0;
  else if (a == b || a->tag == K_INL) result = 1;
  else if (a->tag == K_MAX)
    result = dominated(k, a->a, b) && dominated(k, a->b, b);
  else if (b->tag == K_MAX)
    result = dominated(k, a, b->a) || dominated(k, a, b->b);
  else if (a->tag == K_INR && b->tag == K_INR &&
           head(k, a->a)->tag == K_CODE && head(k, b->a)->tag == K_CODE)
    result = head(k, a->a)->number <= head(k, b->a)->number;
  else result = convert(k, a, b);
  k->depth--;
  return good(k) && result;
}

static int compare(K *k, Node *a, Node *b, int eta) {
  World w = {0};
  Node *ta, *tb;
  a = head(k, a);
  b = head(k, b);
  if (!good(k) || a == b) return good(k);
  if (a->tag == K_VAR && b->tag == K_VAR && a->number == b->number) return 1;
  ta = a->ty ? head(k, a->ty) : NULL;
  tb = b->ty ? head(k, b->ty) : NULL;
  if (!good(k)) return 0;
  if (ta == k->dim && tb == k->dim) {
    PairDim x = dimension(k, &w, a);
    PairDim y = dimension(k, &w, b);
    return dim_eq(x, y);
  }
  if (ta == k->face && tb == k->face) {
    Form x = faces(k, &w, a);
    Form y = faces(k, &w, b);
    return form_eq(x, y);
  }
  if (ta == k->unit && tb == k->unit) return 1;
  if (a->tag == K_MAX || b->tag == K_MAX)
    return ta && tb && convert(k, ta, tb) && dominated(k, a, b) && dominated(k, b, a);
  if (eta && ta && tb) {
    if (ta->tag == K_SIGMA && tb->tag == K_SIGMA &&
        !(a->tag == K_PAIR && b->tag == K_PAIR) &&
        (a->tag == K_PAIR || b->tag == K_PAIR || ta->ty != k->kind))
      return convert(k, projection(k, a, 0), projection(k, b, 0)) &&
             convert(k, projection(k, a, 1), projection(k, b, 1));
    if ((ta->tag == K_PI || ta->tag == K_ONCE) && ta->tag == tb->tag &&
        !(a->tag == K_LAM && b->tag == K_LAM) &&
        (a->tag == K_LAM || b->tag == K_LAM || ta->ty != k->kind)) {
      Node *domain = ta->a->ty, *x;
      if (!convert(k, domain, tb->a->ty)) return 0;
      x = var(k, domain);
      return convert(k, app(k, a, x), app(k, b, x));
    }
    if (ta->tag == K_PATH && tb->tag == K_PATH &&
        !(a->tag == K_LINE && b->tag == K_LINE) &&
        (a->tag == K_LINE || b->tag == K_LINE || ta->ty != k->kind)) {
      Node *x = var(k, k->dim);
      return convert(k, path_at(k, a, x), path_at(k, b, x));
    }
  }
  if (a->tag != b->tag || a->number != b->number) return 0;
  if (a->tag == K_VAR) return 1;
  if (a->tag == K_APP || a->tag == K_AT)
    return convert_mode(k, a->a, b->a, 0) && convert(k, a->b, b->b);
  if (a->tag == K_FST || a->tag == K_SND)
    return convert_mode(k, a->a, b->a, 0);
  if (a->tag == K_CASE || a->tag == K_SELECT)
    return convert_mode(k, a->a, b->a, 0) && convert(k, a->b, b->b) &&
           convert(k, a->c, b->c) && convert(k, a->d, b->d);
  if (a->tag == K_REC)
    return convert(k, a->a, b->a) && convert(k, a->b, b->b) &&
           convert(k, a->c, b->c) && convert_mode(k, a->d, b->d, 0);
  if (a->tag == K_UNGLUE)
    return convert(k, a->a, b->a) && convert_mode(k, a->b, b->b, 0);
  if (a->tag == K_GLUE)
    return convert(k, a->a, b->a) && convert(k, a->b, b->b) &&
           under(k, a->b, a->c, b->c) && under(k, a->b, a->d, b->d);
  if (a->tag == K_GLUE_VAL)
    return convert(k, a->a, b->a) && convert(k, a->b, b->b) && under(k, a->a->b, a->c, b->c);
  if (a->tag == K_COMP)
    return convert(k, a->a, b->a) && convert(k, a->b, b->b) &&
           convert(k, a->d, b->d) && same_system(k, a->c, b->c);
  if (binder(a->tag)) {
    Node *x;
    /* A shared variable has one domain. Its two scopes still need
       conversion, but neither needs a fresh copy or a renaming. */
    if (a->a == b->a) return convert(k, a->b, b->b);
    if (!convert(k, a->a->ty, b->a->ty)) return 0;
    x = var(k, a->a->ty);
    return convert(k, inst(k, a->b, a->a, x), inst(k, b->b, b->a, x));
  }
  return convert(k, a->a, b->a) && convert(k, a->b, b->b) &&
         convert(k, a->c, b->c) && convert(k, a->d, b->d);
}

static int convert_mode(K *k, Node *a, Node *b, int eta) {
  int ok;
  if (!a || !b || a == b) return a == b && good(k);
  if (!enter_cube(k)) return 0;
  /* Share completed comparisons of dependent subterms. Use the
     allocation order for deterministic eviction. Hits still charge
     a step and need the same inputs, mode and assumptions. */
  unsigned slot = (a->serial * 65599u + b->serial) % 2048;
  Conversion *pair = &k->recent[slot];
  if (pair->a == a && pair->b == b && pair->eta == eta && pair->context == k->assume) {
    k->depth--;
    return 1;
  }
  ok = compare(k, a, b, eta);
  if (ok && good(k)) *pair = (Conversion){a, b, k->assume, eta};
  k->depth--;
  return ok && good(k);
}

/* Check each compatible conjunction, never only the vertices of a cube.
   All unassigned dimensions stay as variables. */
int restrictions(K *k, Node *face, Node *a, Node *b, int (*test)(K *, Node *, Node *)) {
  World w = {0};
  Form f;
  unsigned i, j;
  Image map[CUBE_VARS];
  if (face == k->top) return test(k, a, b);
  f = faces(k, &w, face);
  for (i = 0; i < f.n && good(k); i++) {
    Image *rest = NULL;
    Node *left, *right;
    for (j = 0; j < w.n; j++) {
      unsigned assignment = (unsigned)((f.clauses[i] >> (2 * j)) & 3);
      if (!assignment) continue;
      map[j].from = w.names[j];
      map[j].to = assignment == 1 ? k->zero : k->one;
      map[j].rest = rest;
      map[j].generation = ++k->generation;
      rest = map + j;
    }
    left = substitute(k, a, rest);
    right = substitute(k, b, rest);
    if (!test(k, left, right)) return 0;
  }
  return good(k);
}

int under(K *k, Node *face, Node *a, Node *b) {
  return restrictions(k, face, a, b, convert);
}

int equal(K *k, Node *a, Node *b) { return under(k, k->assume, a, b); }
