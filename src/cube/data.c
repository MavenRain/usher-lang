#include "cube/term.h"
#include <string.h>

static Node *number(K *k, uint64_t value) {
  Node *n = node(k, K_NUMBER, k->nat, NULL, NULL, NULL, NULL);
  if (good(k)) n->number = value;
  return n;
}

static Node *finite(K *k, Node *size) {
  return node(k, K_FIN, k->u[0], size, NULL, NULL, NULL);
}

static Node *product(K *k, Node *a, Node *b) {
  return node(k, K_SIGMA, k->u[0], var(k, a), b, NULL, NULL);
}

/* Fin kind -> Unit has just one value by eta. The distinct domains keep
   provider, endpoint and incarnation apart without reserving new names. */
static Node *identifier(K *k, unsigned kind) {
  Node *tag = pi(k, var(k, finite(k, number(k, kind))), k->unit);
  return product(k, tag, k->nat);
}

Node *target_type(K *k) {
  Node *provider = identifier(k, 0), *endpoint = identifier(k, 1);
  return product(k, provider, product(k, endpoint, identifier(k, 2)));
}

static Node *optional(K *k, Node *a) {
  return node(k, K_SUM, sort_of(k, k->unit, a, K_SUM), k->unit, a, NULL, NULL);
}

static Node *option_value(K *k, Node *type, Node *value) {
  if (value) return node(k, K_INR, type, value, NULL, NULL, NULL);
  return node(k, K_INL, type, node(k, K_STAR, k->unit, NULL, NULL, NULL, NULL),
              NULL, NULL, NULL);
}

/* Proof rules for small ordinary data. The motive stays in the neutral
   term. In particular, equal arms need not mean equal motives. */
static Node *family(K *k, const Term *t, Node *domain) {
  uint64_t saved = k->touched;
  Node *p;
  k->touched = 0;
  p = elab(k, t, pi(k, var(k, domain), k->u[0]));
  if (k->touched) fail(k, "CUBE_CAPTURE", "a data family cannot capture affine data");
  k->touched |= saved;
  return good(k) ? p : &k->error;
}

static Node *flag_cases(K *k, const Spine *s) {
  Node *b = elab(k, s->arg[0], k->flag);
  Node *p = family(k, s->arg[1], k->flag);
  uint64_t common = k->used;
  Node *y = elab(k, s->arg[2], app(k, p, node(k, K_YES, k->flag, NULL, NULL, NULL, NULL)));
  uint64_t used = k->used;
  Node *n;
  k->used = common;
  n = elab(k, s->arg[3], app(k, p, node(k, K_NO, k->flag, NULL, NULL, NULL, NULL)));
  k->used |= used;
  return node(k, K_SELECT, app(k, p, b), b, y, n, p);
}

static Node *code(K *k, Node *ty, uint64_t index) {
  Node *c = node(k, K_CODE, ty, ty == k->failure ? ty : ty->a, NULL, NULL, NULL);
  if (good(k)) c->number = index;
  return c;
}

/* Count the supplied arms before narrowing the bound or doing work
   proportional to it. The spine limit counts the motive and index. */
static Node *finite_cases(K *k, const Spine *s, Node *v, Node *ty) {
  Node *size = ty == k->failure ? number(k, 7) : head(k, ty->a), *p, *arms = NULL;
  uint64_t common, used;
  unsigned i;
  if (size->tag != K_NUMBER || size->number != s->count - 2)
    return fail(k, "REFUSE_PARTIAL", "give one arm for each code in a known finite bound");
  p = family(k, s->arg[0], ty);
  common = used = k->used;
  for (i = s->count - 2; i && good(k); i--) {
    Node *arm;
    k->used = common;
    arm = elab(k, s->arg[i], app(k, p, code(k, ty, i - 1)));
    used |= k->used;
    arms = node(k, K_ARM, k->kind, arm, arms, NULL, NULL);
  }
  k->used = used;
  return node(k, K_TABLE, app(k, p, v), v, p, arms, NULL);
}

static Node *list_fold(K *k, const Spine *s, Node *v, Node *ty) {
  Node *p, *z, *x, *xs, *ih, *next, *step;
  if (!arity(k, s, 4)) return &k->error;
  p = family(k, s->arg[0], ty);
  z = elab(k, s->arg[1], app(k, p, node(k, K_NIL, ty, ty->a, NULL, NULL, NULL)));
  x = var(k, ty->a);
  xs = var(k, ty);
  ih = var(k, app(k, p, xs));
  next = node(k, K_CONS, ty, x, xs, NULL, NULL);
  step = elab(k, s->arg[2], pi(k, x, pi(k, xs, pi(k, ih, app(k, p, next)))));
  return node(k, K_FOLD, app(k, p, v), v, p, z, step);
}

/* The two branches must cover the injections at their own indices.
   This eliminator has a small ordinary motive. Affine sums still use
   the separate branch accounting in either. */
static Node *sum_fold(K *k, const Spine *s, Node *v, Node *ty) {
  Node *p, *x, *y, *l, *r;
  if (s->count != 4) return fail(k, "REFUSE_PARTIAL", "give both sum branches");
  if (head(k, ty->ty) != k->u[0])
    return fail(k, "CUBE_TYPE", "dependent sum cases need a small ordinary sum");
  p = family(k, s->arg[0], ty);
  x = var(k, ty->a);
  y = var(k, ty->b);
  l = elab(k, s->arg[1], pi(k, x, app(k, p, node(k, K_INL, ty, x, NULL, NULL, NULL))));
  r = elab(k, s->arg[2], pi(k, y, app(k, p, node(k, K_INR, ty, y, NULL, NULL, NULL))));
  return node(k, K_CASE, app(k, p, v), v, l, r, p);
}

/* The indexed form of natEq returns a path or a refutation. Accept
   only naturals or two indices of the same bound. */
static Node *decide(K *k, const Spine *s) {
  uint64_t saved = k->touched;
  Node *a, *x, *y, *path, *apart;
  k->touched = 0;
  a = head(k, elab(k, s->arg[0], k->u[0]));
  if (a != k->nat && a->tag != K_FIN) {
    k->touched |= saved;
    return fail(k, "CUBE_TYPE", "expected Nat or a finite index type");
  }
  x = elab(k, s->arg[1], a);
  y = elab(k, s->arg[2], a);
  if (k->touched) fail(k, "CUBE_CAPTURE", "a decision type cannot capture affine data");
  k->touched |= saved;
  if (!good(k)) return &k->error;
  path = path_type(k, lam(k, var(k, k->dim), a), x, y);
  apart = pi(k, var(k, path), finite(k, number(k, 0)));
  return node(k, K_DECIDE, node(k, K_SUM, k->u[0], path, apart, NULL, NULL), x, y, a, NULL);
}

static Node *arithmetic(K *k, const Spine *s, Tag tag) {
  Node *x, *y, *result;
  if (!arity(k, s, 2)) return &k->error;
  x = elab(k, s->arg[0], k->nat);
  y = elab(k, s->arg[1], k->nat);
  if (tag == K_CHECK_FIN) result = optional(k, finite(k, x));
  else if (tag == K_CHECK_ADD) result = optional(k, k->nat);
  else if (tag == K_NAT_SUB) result = k->nat;
  else result = k->flag;
  return node(k, tag, result, x, y, NULL, NULL);
}

Node *data_form(K *k, const Spine *s, Node *hint) {
  Node *a, *xs, *ty, *index, *size;
  if (named(s, "natEq") && s->count == 3) return decide(k, s);
  if (named(s, "natEq")) return arithmetic(k, s, K_NAT_EQ);
  if (named(s, "natLe")) return arithmetic(k, s, K_NAT_LE);
  if (named(s, "natSub")) return arithmetic(k, s, K_NAT_SUB);
  if (named(s, "checkedAdd")) return arithmetic(k, s, K_CHECK_ADD);
  if (named(s, "checkedFin")) return arithmetic(k, s, K_CHECK_FIN);
  if (named(s, "indexOf")) {
    if (!arity(k, s, 1)) return &k->error;
    a = elab(k, s->arg[0], NULL);
    if (head(k, a->ty)->tag != K_FIN)
      return fail(k, "CUBE_TYPE", "indexOf requires a bounded index");
    return node(k, K_INDEX, k->nat, a, NULL, NULL, NULL);
  }
  if (named(s, "Text")) {
    if (!arity(k, s, 0)) return &k->error;
    /* Unicode scalar ranks. Skip the surrogate block. */
    return node(k, K_LIST, k->u[0], finite(k, number(k, 1112064)), NULL, NULL, NULL);
  }
  if (named(s, "Option")) {
    if (!arity(k, s, 1)) return &k->error;
    a = as_type(k, s->arg[0]);
    if (!good(k) || !a->ty || (head(k, a->ty)->tag != K_U && head(k, a->ty)->tag != K_AFF))
      return fail(k, "CUBE_TYPE", "Option needs an object type");
    return optional(k, a);
  }
  if (named(s, "none") || named(s, "some")) {
    int present = named(s, "some");
    if (!arity(k, s, present ? 1 : 0)) return &k->error;
    ty = hint ? head(k, hint) : NULL;
    if (!ty || ty->tag != K_SUM || !equal(k, ty->a, k->unit))
      return fail(k, "CUBE_TYPE", "expected an option type");
    return option_value(k, ty, present ? elab(k, s->arg[0], ty->b) : NULL);
  }
  if (named(s, "flagIf") && s->count == 4) return flag_cases(k, s);
  if (named(s, "Fin") || named(s, "fin")) {
    int value = named(s, "fin");
    if (!arity(k, s, value ? 2 : 1)) return &k->error;
    if (value && s->arg[0]->kind == TERM_VAR && !strcmp(s->arg[0]->name, "Failure")) {
      ty = k->failure;
      size = number(k, 7);
    } else {
      size = elab(k, s->arg[0], k->nat);
      ty = finite(k, size);
    }
    if (!value) return ty;
    size = head(k, size);
    index = head(k, elab(k, s->arg[1], k->nat));
    if (size->tag != K_NUMBER || index->tag != K_NUMBER || index->number >= size->number)
      return fail(k, "CUBE_FIN", "a known code strictly below its bound is required");
    return code(k, ty, index->number);
  }
  if (named(s, "List") || named(s, "nil")) {
    if (!arity(k, s, 1)) return &k->error;
    a = elab(k, s->arg[0], k->u[0]);
    ty = node(k, K_LIST, k->u[0], a, NULL, NULL, NULL);
    return named(s, "nil") ? node(k, K_NIL, ty, a, NULL, NULL, NULL) : ty;
  }
  if (named(s, "cons")) {
    if (!arity(k, s, 2)) return &k->error;
    xs = elab(k, s->arg[1], NULL);
    ty = head(k, xs->ty);
    if (ty->tag != K_LIST) return fail(k, "CUBE_TYPE", "cons needs a list tail");
    a = elab(k, s->arg[0], ty->a);
    return node(k, K_CONS, ty, a, xs, NULL, NULL);
  }
  if (named(s, "fold")) {
    if (s->count < 2) return fail(k, "REFUSE_PARTIAL", "fold needs a motive and input");
    xs = elab(k, s->arg[s->count - 1], NULL);
    ty = head(k, xs->ty);
    if (ty->tag == K_LIST) return list_fold(k, s, xs, ty);
    if (ty->tag == K_SUM) return sum_fold(k, s, xs, ty);
    if (ty->tag == K_FIN || ty == k->failure) return finite_cases(k, s, xs, ty);
    return fail(k, "CUBE_TYPE", "fold needs a list, sum or finite code");
  }
  return NULL;
}

/* Unequal constructors give a separating predicate. Transport unit
   along the purported path into Fin 0 using the ordinary Kan rule. */
static Node *decide_step(K *k, Node *n, Node *x) {
  Node *y, *p, *i, *at, *test, *family, *absurd;
  Tag tag = n->c->tag == K_FIN ? K_CODE : K_NUMBER;
  if (x->tag != tag) return n;
  y = head(k, n->b);
  if (y->tag != tag) return n;
  if (x->number == y->number)
    return node(k, K_INL, n->ty, constant_line(k, x), NULL, NULL, NULL);
  p = var(k, n->ty->a);
  i = var(k, k->dim);
  at = path_at(k, p, i);
  if (tag == K_CODE) at = node(k, K_INDEX, k->nat, at, NULL, NULL, NULL);
  test = node(k, K_NAT_EQ, k->flag, at, number(k, y->number), NULL, NULL);
  family = lam(k, i, node(k, K_SELECT, k->u[0], test, finite(k, number(k, 0)), k->unit, NULL));
  absurd = composition(k, family, node(k, K_STAR, k->unit, NULL, NULL, NULL, NULL),
                       NULL, k->zero, k->one);
  return node(k, K_INR, n->ty, lam(k, p, absurd), NULL, NULL, NULL);
}

Node *data_step(K *k, Node *n) {
  Node *v = head(k, n->a);
  if (n->tag == K_DECIDE) return decide_step(k, n, v);
  if (n->tag == K_INDEX) return v->tag == K_CODE ? number(k, v->number) : n;
  if (n->tag != K_TABLE && n->tag != K_FOLD) {
    Node *w;
    uint64_t x, y;
    int yes;
    if (v->tag != K_NUMBER) return n;
    w = head(k, n->b);
    if (w->tag != K_NUMBER) return n;
    x = v->number;
    y = w->number;
    if (n->tag == K_NAT_SUB) return number(k, x < y ? 0 : x - y);
    if (n->tag == K_CHECK_ADD)
      return option_value(k, n->ty, x <= UINT64_MAX - y ? number(k, x + y) : NULL);
    if (n->tag == K_CHECK_FIN)
      return option_value(k, n->ty, y < x ? code(k, n->ty->b, y) : NULL);
    yes = n->tag == K_NAT_EQ ? x == y : x <= y;
    return node(k, yes ? K_YES : K_NO, k->flag, NULL, NULL, NULL, NULL);
  }
  if (n->tag == K_TABLE) {
    Node *arm = n->c;
    uint64_t i;
    if (v->tag != K_CODE) return n;
    for (i = v->number; i && arm; i--) arm = arm->b;
    if (!arm) return fail(k, "CUBE_FIN", "missing finite arm");
    return arm->a;
  }
  if (v->tag == K_NIL) return n->c;
  if (v->tag == K_CONS) {
    Node *tail = node(k, K_FOLD, app(k, n->b, v->b), v->b, n->b, n->c, n->d);
    return app(k, app(k, app(k, n->d, v->a), v->b), tail);
  }
  return n;
}
