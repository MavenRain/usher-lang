#include "cube/term.h"
#include "cube/authority.h"
#include "cube/embed.h"
#include "front/check.h"
#include <string.h>

int cube_marker(const Term *type) {
  return type && type->kind == TERM_APP && type->left->kind == TERM_VAR &&
         !strcmp(type->left->name, "Proof");
}

static Node *lookup(const Binding *b, const char *name) {
  for (; b; b = b->next) if (b->name && !strcmp(b->name, name)) return b->value;
  return NULL;
}

int cube_name(const Machine *m, const char *name) {
  return m->cube && lookup(m->cube->globals, name) != NULL;
}

int cube_reserved(const char *name) {
  static const char *const names[] = {
    "Proof", "Dim", "DimEq", "zero", "one", "meet", "join", "swap",
    "FaceEq", "at0", "at1", "cup", "cap", "top", "bot", "same",
    "Path", "PathP", "line", "at", "ap",
    "comp", "fill", "tube", "closed", "coe", "hcomp",
    "fst", "snd", "Equiv", "Glue", "glue", "unglue", "ua",
    "isContr", "isProp", "isSet", "Trunc", "inc", "truncProp", "recTrunc",
    "Aff", "Once", "Ticket", "Target", "Guard", "require", "useId", "ticketData",
    "UseId", "TicketData", "Failure", "Result", "Act", "split", "Text"
  };
  unsigned i;
  for (i = 0; i < sizeof names / sizeof names[0]; i++)
    if (!strcmp(name, names[i])) return 1;
  return embedding_name(name, strlen(name)) || authority_name(name, strlen(name));
}

static Node *atom(K *k, Tag tag, Node *ty) {
  return node(k, tag, ty, NULL, NULL, NULL, NULL);
}

static void init(K *k, Machine *m) {
  int i;
  k->m = m;
  k->fuel = 1000000;
  k->error.ty = k->error.a = k->error.b = k->error.c = k->error.d = &k->error;
  k->kind = atom(k, K_KIND, NULL);
  for (i = 3; i >= 0; i--) {
    k->u[i] = atom(k, K_U, i == 3 ? k->kind : k->u[i+1]);
    k->u[i]->number = (uint64_t)i;
    k->aff[i] = atom(k, K_AFF, k->kind);
    k->aff[i]->number = (uint64_t)i;
  }
  k->dim = atom(k, K_DIM, k->kind);
  k->face = atom(k, K_FACE, k->kind);
  k->zero = atom(k, K_ZERO, k->dim);
  k->one = atom(k, K_ONE, k->dim);
  k->top = atom(k, K_TOP, k->face);
  k->bot = atom(k, K_BOT, k->face);
  k->assume = k->top;
  k->nat = atom(k, K_NAT, k->u[0]);
  k->unit = atom(k, K_UNIT, k->u[0]);
  k->flag = atom(k, K_FLAG, k->u[0]);
  k->target = target_type(k);
  k->data = atom(k, K_DATA_TYPE, k->u[0]);
  k->use = atom(k, K_USE_TYPE, k->u[0]);
  k->failure = atom(k, K_FAILURE, k->u[0]);
}

int named(const Spine *s, const char *name) { return !strcmp(s->name, name); }

int arity(K *k, const Spine *s, unsigned count) {
  if (s->count != count)
    diag_fail(k->m->diag, "CUBE_ARITY", k->m->def, "%s needs %u arguments", s->name, count);
  return good(k);
}

Node *as_type(K *k, const Term *t) {
  Node *a, *s;
  k->erased++;
  a = elab(k, t, NULL);
  k->erased--;
  if (!a || !a->ty) return fail(k, "CUBE_TYPE", "expected a type");
  s = head(k, a->ty);
  if (s->tag == K_U || s->tag == K_AFF || a->tag == K_AFF || a == k->dim || a == k->face ||
      (s == k->kind && (a->tag == K_PI || a->tag == K_DEQ || a->tag == K_FEQ))) return a;
  return fail(k, "CUBE_TYPE", "expected a type");
}

Node *bind_body(K *k, const Term *t, Node *x, Node *hint, int type) {
  Binding bind;
  Node *v;
  if (!t || (t->kind != TERM_LAM && t->kind != TERM_PI && t->kind != TERM_SIGMA))
    return fail(k, "CUBE_TYPE", "expected a binder");
  if (t->name && (cube_reserved(t->name) || core_reserved(t->name)))
    return fail(k, "REFUSE_NAME", "a proof binder shadows a primitive");
  if (t->kind == TERM_LAM && t->left && !equal(k, as_type(k, t->left), x->ty))
    return fail(k, "CUBE_TYPE", "the binder annotation disagrees with its domain");
  bind.name = t->name;
  bind.value = x;
  bind.bit = 0;
  if (affine(k, x->ty)) {
    if (k->live == UINT64_MAX) return fail(k, "CUBE_LIMIT", "too many live affine binders");
    bind.bit = ~k->live & (k->live + 1);
    k->live |= bind.bit;
  }
  bind.next = k->locals;
  k->locals = &bind;
  v = type ? as_type(k, t->right) : elab(k, t->right, hint);
  k->locals = bind.next;
  k->used &= ~bind.bit;
  k->touched &= ~bind.bit;
  k->live &= ~bind.bit;
  return v;
}

static Node *lambda(K *k, const Term *t, Node *hint) {
  Node *x, *v, *expected = NULL;
  uint64_t saved = k->touched, captured;
  int once = 0;
  if (hint) {
    Node *fn = head(k, hint);
    once = fn->tag == K_ONCE;
    if (fn->tag != K_PI && !once) return fail(k, "CUBE_TYPE", "fun needs a function type");
    x = var(k, fn->a->ty);
    expected = inst(k, fn->b, fn->a, x);
  } else {
    if (!t->left) return fail(k, "CUBE_TYPE", "specify the function domain");
    x = var(k, as_type(k, t->left));
  }
  k->touched = 0;
  v = bind_body(k, t, x, expected, 0);
  captured = k->touched;
  k->touched = saved | captured;
  if (!once && captured)
    return fail(k, "CUBE_CAPTURE", "a reusable function cannot capture affine data. Use Once");
  /* With a known function type, bind_body checked any annotation and
     checked v at the instantiated codomain. We can reuse that type. */
  if (hint) return node(k, K_LAM, hint, x, v, NULL, NULL);
  return lam(k, x, v);
}

static Node *apply_spine(K *k, Node *v, const Spine *s) {
  unsigned i;
  for (i = 0; i < s->count && good(k); i++) {
    Node *ty = head(k, v->ty);
    if (ty->tag == K_PATH) {
      v = path_at(k, v, elab(k, s->arg[i], k->dim));
    } else if (ty->tag == K_PI || ty->tag == K_ONCE) {
      v = app(k, v, elab(k, s->arg[i], ty->a->ty));
    } else return fail(k, "CUBE_TYPE", "only functions and paths take arguments");
  }
  return v;
}

static Node *connection(K *k, const Spine *s, Tag tag, Node *domain, Node *result, unsigned count) {
  Node *a, *b = NULL;
  if (!arity(k, s, count)) return &k->error;
  a = elab(k, s->arg[0], domain);
  if (count == 2) b = elab(k, s->arg[1], domain);
  if (tag == K_AT0 || tag == K_AT1) positive(k, a);
  return node(k, tag, result, a, b, NULL, NULL);
}

Node *bind_line(K *k, const Term *t, Node *x, Node *hint) {
  uint64_t saved = k->touched, captured;
  Node *v;
  k->touched = 0;
  v = bind_body(k, t, x, hint, 0);
  captured = k->touched;
  k->touched = saved | captured;
  if (captured)
    return fail(k, "CUBE_CAPTURE", "a reusable line cannot capture affine data");
  return v;
}

static Node *check_line(K *k, const Term *term, Node *hint) {
  Node *i = var(k, k->dim);
  Node *p = hint ? head(k, hint) : NULL;
  Node *v;
  if (!p || p->tag != K_PATH || term->kind != TERM_LAM)
    return fail(k, "CUBE_TYPE", "line needs a path type and a dimension binder");
  v = bind_line(k, term, i, app(k, p->a, i));
  if (!equal(k, inst(k, v, i, k->zero), p->b))
    return fail(k, "CUBE_LEFT", "the line has the wrong zero endpoint");
  if (!equal(k, inst(k, v, i, k->one), p->c))
    return fail(k, "CUBE_RIGHT", "the line has the wrong one endpoint");
  return line(k, p, lam(k, i, v));
}

static Node *map_path(K *k, Node *f, Node *p) {
  Node *fn = head(k, f->ty), *ty = head(k, p->ty);
  Node *i = var(k, k->dim);
  Node *x, *y, *value, *family;
  if (fn->tag != K_PI || ty->tag != K_PATH || !equal(k, app(k, ty->a, i), fn->a->ty))
    return fail(k, "CUBE_TYPE", "ap needs a function on the path domain");
  x = app(k, f, ty->b);
  y = app(k, f, ty->c);
  value = app(k, f, path_at(k, p, i));
  family = lam(k, i, value->ty);
  return line(k, path_type(k, family, x, y), lam(k, i, value));
}

static Node *path_form(K *k, const Spine *s) {
  Node *i = var(k, k->dim);
  Node *t, *family, *a, *b;
  if (!arity(k, s, 3)) return &k->error;
  if (named(s, "PathP") && s->arg[0]->kind != TERM_LAM)
    return fail(k, "CUBE_TYPE", "PathP needs a family with a dimension binder");
  t = named(s, "Path") ? as_type(k, s->arg[0]) : bind_body(k, s->arg[0], i, NULL, 1);
  family = lam(k, i, t);
  a = elab(k, s->arg[1], app(k, family, k->zero));
  b = elab(k, s->arg[2], app(k, family, k->one));
  return path_type(k, family, a, b);
}

static Node *primitive(K *k, const Spine *s, Node *hint) {
  Node *v = NULL;
  if (named(s, "Dim")) v = k->dim;
  else if (named(s, "zero")) v = k->zero;
  else if (named(s, "one")) v = k->one;
  else if (named(s, "top")) v = k->top;
  else if (named(s, "bot")) v = k->bot;
  else if (named(s, "Nat")) v = k->nat;
  else if (named(s, "Flag")) v = k->flag;
  else if (named(s, "Unit")) v = k->unit;
  else if (named(s, "unit")) v = atom(k, K_STAR, k->unit);
  else if (named(s, "flagYes")) v = atom(k, K_YES, k->flag);
  else if (named(s, "flagNo")) v = atom(k, K_NO, k->flag);
  if (v) return arity(k, s, 0) ? v : &k->error;
  if (hint == k->dim && named(s, "pair"))
    return fail(k, "CUBE_DIM", "arbitrary coordinate pairs are not generated dimensions");
  if (named(s, "swap")) return connection(k, s, K_SWAP, k->dim, k->dim, 1);
  if (named(s, "meet")) return connection(k, s, K_MEET, k->dim, k->dim, 2);
  if (named(s, "join")) return connection(k, s, K_JOIN, k->dim, k->dim, 2);
  if (named(s, "at0")) return connection(k, s, K_AT0, k->dim, k->face, 1);
  if (named(s, "at1")) return connection(k, s, K_AT1, k->dim, k->face, 1);
  if (named(s, "cap")) return connection(k, s, K_CAP, k->face, k->face, 2);
  if (named(s, "cup")) return connection(k, s, K_CUP, k->face, k->face, 2);
  if (named(s, "DimEq")) return connection(k, s, K_DEQ, k->dim, k->kind, 2);
  if (named(s, "FaceEq")) return connection(k, s, K_FEQ, k->face, k->kind, 2);
  if (named(s, "same")) {
    Node *eq = hint ? head(k, hint) : NULL;
    if (!arity(k, s, 0)) return &k->error;
    if (!eq || (eq->tag != K_DEQ && eq->tag != K_FEQ))
      return fail(k, "CUBE_TYPE", "same requires dimension or face equality");
    if (!equal(k, eq->a, eq->b))
      return fail(k, eq->tag == K_DEQ ? "CUBE_PAIR" : "CUBE_FACE", "the normal forms differ");
    return atom(k, K_SAME, hint);
  }
  if (named(s, "Path") || named(s, "PathP")) return path_form(k, s);
  if (named(s, "line") && arity(k, s, 1)) return check_line(k, s->arg[0], hint);
  if (named(s, "refl") && arity(k, s, 1)) {
    uint64_t saved = k->touched, captured;
    k->touched = 0;
    v = elab(k, s->arg[0], NULL);
    captured = k->touched;
    k->touched = saved | captured;
    if (captured) return fail(k, "CUBE_CAPTURE", "a reusable line cannot capture affine data");
    return constant_line(k, v);
  }
  if (named(s, "at") && arity(k, s, 2)) {
    v = elab(k, s->arg[0], NULL);
    return path_at(k, v, elab(k, s->arg[1], k->dim));
  }
  if (named(s, "ap") && arity(k, s, 2)) {
    uint64_t saved = k->touched, captured;
    Node *p;
    k->touched = 0;
    v = elab(k, s->arg[0], NULL);
    p = elab(k, s->arg[1], NULL);
    captured = k->touched;
    k->touched = saved | captured;
    if (captured) return fail(k, "CUBE_CAPTURE", "a reusable line cannot capture affine data");
    return map_path(k, v, p);
  }
  v = kan_form(k, s);
  if (v) return v;
  v = data_form(k, s, hint);
  if (v) return v;
  v = embedding_form(k, s);
  if (v) return v;
  v = logic_form(k, s, hint);
  if (v) return v;
  v = glue_form(k, s);
  if (v) return v;
  v = affine_form(k, s, hint);
  if (v) return v;
  v = authority_form(k, s);
  if (v) return v;
  return fail(k, "CUBE_NAME", "unknown proof name");
}

int split_spine(K *k, const Term *t, Spine *s) {
  unsigned i;
  const Term *h = t;
  s->count = 0;
  while (h->kind == TERM_APP) {
    if (s->count == 32) {
      fail(k, "CUBE_LIMIT", "too many proof arguments");
      return 0;
    }
    s->count++;
    h = h->left;
  }
  for (i = s->count; i; i--) {
    s->arg[i-1] = t->right;
    t = t->left;
  }
  s->name = h->kind == TERM_VAR ? h->name : NULL;
  return good(k);
}

static Node *application(K *k, const Term *t, Node *hint) {
  Spine s = {0};
  Node *v;
  if (!split_spine(k, t, &s)) return &k->error;
  if (!s.name) {
    while (t->kind == TERM_APP) t = t->left;
    return apply_spine(k, elab(k, t, NULL), &s);
  }
  {
    Binding *local = k->locals;
    while (local && (!local->name || strcmp(local->name, s.name))) local = local->next;
    v = local ? local->value : NULL;
    if (local && !k->spec) {
      k->touched |= local->bit;
      if (!k->erased) {
        if (local->bit & k->used)
          return fail(k, "CUBE_AFFINE", "an affine variable was used twice on one execution path");
        k->used |= local->bit;
      }
    }
  }
  if (!v) {
    v = lookup(k->globals, s.name);
    if (v && k->m->body_use) k->m->body_use(k->m->context, s.name);
  }
  if (!v) {
    unsigned take = named(&s, "fst") || named(&s, "snd") || named(&s, "truncProp") ? 1 :
                    named(&s, "at") ? 2 : named(&s, "ua") ? 3 : 0;
    if (take && s.count > take) {
      Spine prefix = s;
      unsigned i;
      prefix.count = take;
      v = primitive(k, &prefix, NULL);
      s.count -= take;
      for (i = 0; i < s.count; i++) s.arg[i] = s.arg[i + take];
    }
  }
  return v ? apply_spine(k, v, &s) : primitive(k, &s, hint);
}

static Node *infer_term(K *k, const Term *t, Node *hint) {
  Node *x, *body;
  switch (t->kind) {
  case TERM_NAT:
    x = atom(k, K_NUMBER, k->nat);
    x->number = t->nat;
    return x;
  case TERM_UNIV:
    if (t->nat > 2) return fail(k, "CUBE_LEVEL", "expected Type 0, Type 1 or Type 2");
    return uni(k, (unsigned)t->nat);
  case TERM_PI:
  case TERM_SIGMA:
    x = var(k, as_type(k, t->left));
    body = bind_body(k, t, x, NULL, 1);
    if (t->kind == TERM_PI) return pi(k, x, body);
    return node(k, K_SIGMA, sort_of(k, x->ty, body, K_SIGMA), x, body, NULL, NULL);
  case TERM_LAM:
    return lambda(k, t, hint);
  case TERM_VAR:
  case TERM_APP:
    return application(k, t, hint);
  }
  return fail(k, "CUBE_TYPE", "invalid proof expression");
}

Node *elab(K *k, const Term *t, Node *hint) {
  Node *v;
  if (!t || !enter_cube(k)) return &k->error;
  v = infer_term(k, t, hint);
  if (hint && good(k) && !equal(k, v->ty, hint))
    fail(k, hint == k->dim ? "CUBE_DIM" : "CUBE_TYPE", "the inferred type differs from the expected type");
  k->depth--;
  return good(k) ? v : &k->error;
}

int cube_check(Machine *m, const Decl *d) {
  K *k = m->cube;
  Binding *b;
  Node *type, *term;
  if (!k) {
    m->cube = k = arena_alloc(m->arena, sizeof *k);
    if (!k) return diag_fail(m->diag, "OOM", d->name, "no room for the proof context");
    init(k, m);
  }
  cube_alg(&k->alg, m->arena, m->diag, d->name);
  memset(k->recent, 0, sizeof k->recent);
  memset(k->applied, 0, sizeof k->applied);
  k->fuel = 1000000;
  type = as_type(k, d->type->right);
  if (good(k) && affine(k, type))
    return (fail(k, "CUBE_AFFINE", "top-level proof definitions cannot have affine types"), 0);
  term = elab(k, d->body, type);
  if (!good(k)) return 0;
  b = arena_alloc(m->arena, sizeof *b);
  if (!b) return diag_fail(m->diag, "OOM", d->name, "no room for the checked proof");
  b->name = d->name;
  b->value = term;
  b->next = k->globals;
  k->globals = b;
  return 1;
}
