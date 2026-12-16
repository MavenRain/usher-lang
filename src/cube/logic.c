#include "cube/term.h"

static Node *arrow(K *k, Node *a, Node *b) { return pi(k, var(k, a), b); }

static Node *sigma(K *k, Node *x, Node *b) {
  if (!x || !x->ty || !x->ty->ty || !b || !b->ty)
    return fail(k, "CUBE_TYPE", "expected a type");
  return node(k, K_SIGMA, sort_of(k, x->ty, b, K_SIGMA), x, b, NULL, NULL);
}

static Node *path(K *k, Node *a, Node *x, Node *y) {
  return path_type(k, lam(k, var(k, k->dim), a), x, y);
}

static Node *property(K *k, Node *a, int set) {
  Node *x = var(k, a), *y = var(k, a);
  Node *p = path(k, a, x, y);
  return pi(k, x, pi(k, y, set ? property(k, p, 0) : p));
}

static Node *contractible(K *k, Node *a) {
  Node *c = var(k, a), *x = var(k, a);
  return sigma(k, c, pi(k, x, path(k, a, c, x)));
}

/* Equiv A B is a map with contractible fibers. The fiber over y
   contains x and a path from y to f x. When U is supplied, A is known
   to have type U on the active face even if A->ty is not yet reduced. */
Node *equivalence_in(K *k, Node *a, Node *b, Node *u) {
  Node *f_ty = u ? node(k, K_PI, u, var(k, a), b, NULL, NULL) : arrow(k, a, b);
  Node *f = var(k, f_ty);
  Node *x = var(k, a), *y = var(k, b);
  Node *p = path(k, b, y, app(k, f, x));
  Node *fiber = u ? node(k, K_SIGMA, u, x, p, NULL, NULL) : sigma(k, x, p);
  Node *contr;
  if (u) {
    Node *c = var(k, fiber), *z = var(k, fiber);
    Node *cp = path(k, fiber, c, z);
    contr = node(k, K_SIGMA, u, c, node(k, K_PI, u, z, cp, NULL, NULL), NULL, NULL);
    return node(k, K_SIGMA, u, f, node(k, K_PI, u, y, contr, NULL, NULL), NULL, NULL);
  }
  return sigma(k, f, pi(k, y, contractible(k, fiber)));
}

Node *equivalence(K *k, Node *a, Node *b) {
  return equivalence_in(k, a, b, NULL);
}

Node *projection(K *k, Node *v, int second) {
  Node *ty = head(k, v->ty), *fst;
  if (ty->tag != K_SIGMA) return fail(k, "CUBE_TYPE", "projection needs a dependent pair");
  fst = node(k, K_FST, ty->a->ty, v, NULL, NULL, NULL);
  if (!second) return fst;
  return node(k, K_SND, inst(k, ty->b, ty->a, fst), v, NULL, NULL, NULL);
}

static Node *make_pair(K *k, const Spine *s, Node *hint) {
  Node *a, *b, *type;
  if (!arity(k, s, 2)) return &k->error;
  if (!hint) {
    a = elab(k, s->arg[0], NULL);
    b = elab(k, s->arg[1], NULL);
    type = sigma(k, var(k, a->ty), b->ty);
  } else {
    type = head(k, hint);
    if (type->tag != K_SIGMA) return fail(k, "CUBE_TYPE", "expected a pair type");
    a = elab(k, s->arg[0], type->a->ty);
    b = elab(k, s->arg[1], inst(k, type->b, type->a, a));
  }
  return node(k, K_PAIR, type, a, b, NULL, NULL);
}

/* An inline case arm runs at most once. A named function can also
   serve as a branch. Both arms start with the same available uses. */
static Node *arm(K *k, const Term *t, Node *a, Node *b) {
  if (t->kind == TERM_LAM) return elab(k, t, once(k, var(k, a), b));
  return elab(k, t, arrow(k, a, b));
}

static Node *cases(K *k, const Spine *s, Node *hint, int flags) {
  Node *v, *ty, *left, *right;
  uint64_t common, used;
  if (s->count != 3) return fail(k, "REFUSE_PARTIAL", "both alternatives and a scrutinee are required");
  if (flags) {
    v = elab(k, s->arg[0], k->flag);
    common = k->used;
    left = elab(k, s->arg[1], hint);
    used = k->used;
    k->used = common;
    right = elab(k, s->arg[2], left->ty);
    k->used |= used;
    return node(k, K_SELECT, left->ty, v, left, right, NULL);
  }
  v = elab(k, s->arg[2], NULL);
  ty = head(k, v->ty);
  if (!hint || ty->tag != K_SUM) return fail(k, "CUBE_TYPE", "either needs a sum and a result type");
  common = k->used;
  left = arm(k, s->arg[0], ty->a, hint);
  used = k->used;
  k->used = common;
  right = arm(k, s->arg[1], ty->b, hint);
  k->used |= used;
  return node(k, K_CASE, hint, v, left, right, NULL);
}

static Node *truncated(K *k, Node *a) {
  if (!a || !a->ty || head(k, a->ty)->tag != K_U)
    return fail(k, "CUBE_TYPE", "truncation needs an ordinary type");
  return node(k, K_TRUNC, a->ty, a, NULL, NULL, NULL);
}

static Node *squash(K *k, Node *a) {
  Node *tr = truncated(k, a), *x = var(k, tr), *y = var(k, tr), *i = var(k, k->dim);
  Node *v = node(k, K_SQUASH, tr, x, y, i, NULL);
  return lam(k, x, lam(k, y, line(k, path(k, tr, x, y), lam(k, i, v))));
}

static Node *recursor(K *k, const Spine *s) {
  Node *p, *pr, *t, *tr, *fn;
  if (!arity(k, s, 4)) return &k->error;
  p = as_type(k, s->arg[0]);
  pr = elab(k, s->arg[1], property(k, p, 0));
  t = elab(k, s->arg[3], NULL);
  tr = head(k, t->ty);
  if (tr->tag != K_TRUNC) return fail(k, "CUBE_TYPE", "recTrunc needs a truncated witness");
  fn = elab(k, s->arg[2], arrow(k, tr->a, p));
  return node(k, K_REC, p, p, pr, fn, t);
}

Node *logic_form(K *k, const Spine *s, Node *hint) {
  Node *a, *b, *type, *v;
  if (named(s, "pair") || named(s, "pack")) return make_pair(k, s, hint);
  if (named(s, "fst") || named(s, "snd")) {
    if (!arity(k, s, 1)) return &k->error;
    return projection(k, elab(k, s->arg[0], NULL), named(s, "snd"));
  }
  if (named(s, "Prod") || named(s, "Sum") || named(s, "Equiv")) {
    if (!arity(k, s, 2)) return &k->error;
    a = as_type(k, s->arg[0]);
    b = as_type(k, s->arg[1]);
    if (named(s, "Equiv")) return equivalence(k, a, b);
    if (named(s, "Prod")) return sigma(k, var(k, a), b);
    return node(k, K_SUM, sort_of(k, a, b, K_SUM), a, b, NULL, NULL);
  }
  if (named(s, "inl") || named(s, "inr")) {
    int left = named(s, "inl");
    if (!arity(k, s, 1)) return &k->error;
    type = hint ? head(k, hint) : NULL;
    if (!type || type->tag != K_SUM) return fail(k, "CUBE_TYPE", "expected a sum type");
    v = elab(k, s->arg[0], left ? type->a : type->b);
    return node(k, left ? K_INL : K_INR, type, v, NULL, NULL, NULL);
  }
  if (named(s, "flagIf") || named(s, "either")) return cases(k, s, hint, named(s, "flagIf"));
  if (named(s, "isContr") || named(s, "isProp") || named(s, "isSet") ||
      named(s, "Trunc") || named(s, "truncProp")) {
    if (!arity(k, s, 1)) return &k->error;
    a = as_type(k, s->arg[0]);
    if (named(s, "isContr")) return contractible(k, a);
    if (named(s, "Trunc")) return truncated(k, a);
    if (named(s, "truncProp")) return squash(k, a);
    return property(k, a, named(s, "isSet"));
  }
  if (named(s, "inc")) {
    if (!arity(k, s, 1)) return &k->error;
    type = hint ? head(k, hint) : NULL;
    v = elab(k, s->arg[0], type && type->tag == K_TRUNC ? type->a : NULL);
    return node(k, K_INC, truncated(k, v->ty), v, NULL, NULL, NULL);
  }
  if (named(s, "recTrunc")) return recursor(k, s);
  return NULL;
}

Node *logic_step(K *k, Node *n) {
  Node *v, *x, *y;
  if (n->tag == K_SQUASH) {
    if (under(k, k->top, n->c, k->zero)) return n->a;
    if (under(k, k->top, n->c, k->one)) return n->b;
    return n;
  }
  if (n->tag == K_REC) {
    v = head(k, n->d);
    if (v->tag == K_INC) return app(k, n->c, v->a);
    if (v->tag == K_SQUASH) {
      x = node(k, K_REC, n->ty, n->a, n->b, n->c, v->a);
      y = node(k, K_REC, n->ty, n->a, n->b, n->c, v->b);
      return path_at(k, app(k, app(k, n->b, x), y), v->c);
    }
    return n;
  }
  v = head(k, n->a);
  if (n->tag == K_FST && v->tag == K_PAIR) return v->a;
  if (n->tag == K_SND && v->tag == K_PAIR) return v->b;
  if (n->tag == K_CASE && (v->tag == K_INL || v->tag == K_INR))
    return app(k, v->tag == K_INL ? n->b : n->c, v->a);
  if (n->tag == K_SELECT && (v->tag == K_YES || v->tag == K_NO))
    return v->tag == K_YES ? n->b : n->c;
  return n;
}
