#include "cube/term.h"

Node *intersect(K *k, Node *x, Node *y) {
  if (x == k->top) return y;
  if (y == k->top) return x;
  return node(k, K_CAP, k->face, x, y, NULL, NULL);
}

int affine_family(K *k, Node *ty) {
  Node *t;
  int found = 0;
  if (!ty || !enter_cube(k)) return 0;
  t = head(k, ty);
  if (affine(k, t)) found = 1;
  else if (t->tag == K_PI || t->tag == K_SIGMA)
    found = affine_family(k, t->a->ty) || affine_family(k, t->b);
  else if (t->tag == K_PATH)
    found = affine_family(k, app(k, t->a, var(k, k->dim)));
  else if (t->tag == K_GLUE)
    found = affine_family(k, t->a);
  k->depth--;
  return found;
}

Node *motive(K *k, const Term *t) {
  Node *i = var(k, k->dim);
  Node *a;
  uint64_t saved, captured;
  if (t->kind != TERM_LAM) return fail(k, "CUBE_TYPE", "expected a family with one dimension binder");
  saved = k->touched;
  k->touched = 0;
  a = bind_body(k, t, i, NULL, 1);
  captured = k->touched;
  k->touched = saved | captured;
  if (captured)
    return fail(k, "CUBE_CAPTURE", "a Kan family cannot capture affine data");
  if (head(k, a->ty)->tag != K_U && !affine(k, a))
    return fail(k, "CUBE_TYPE", "a Kan family must be a type");
  return lam(k, i, a);
}

/* A tube is defined under a face of the outside context. The composition
   variable is fresh, so a tube cannot refer to it in its own extent. */
static Node *system_of(K *k, const Term *t, Node *family, Node *base) {
  Node *sys = NULL;
  unsigned count = 0;
  while (good(k)) {
    Spine s;
    Node *face, *i, *v, *fn, *p, *old = k->assume;
    if (!split_spine(k, t, &s) || !s.name) break;
    if (named(&s, "closed") && arity(k, &s, 0)) return sys;
    if (!named(&s, "tube") || !arity(k, &s, 3) || s.arg[1]->kind != TERM_LAM) break;
    if (++count > 32) return fail(k, "CUBE_LIMIT", "too many tube faces");
    face = elab(k, s.arg[0], k->face);
    i = var(k, k->dim);
    k->assume = intersect(k, old, face);
    v = bind_line(k, s.arg[1], i, app(k, family, i));
    fn = lam(k, i, v);
    if (!equal(k, app(k, fn, k->zero), base))
      fail(k, "CUBE_BASE", "a tube disagrees with the base at zero");
    for (p = sys; p && good(k); p = p->c) {
      Node *overlap = intersect(k, k->assume, p->a);
      if (!under(k, overlap, v, app(k, p->b, i)))
        fail(k, "CUBE_OVERLAP", "two tubes disagree on a common face");
    }
    k->assume = old;
    sys = node(k, K_TUBE, k->kind, face, fn, sys, NULL);
    t = s.arg[2];
  }
  return fail(k, "CUBE_SYSTEM", "expected closed or a tube with a face, a line and a system");
}

/* Directed composition has a source and a destination. Filling keeps
   the destination open. At one the same rule gives the cap. */
Node *composition(K *k, Node *family, Node *base, Node *system, Node *from, Node *to) {
  Node *ends;
  if (!positive(k, from) || !positive(k, to)) return &k->error;
  ends = node(k, K_SEGMENT, k->kind, from, to, NULL, NULL);
  return node(k, K_COMP, app(k, family, to), family, base, system, ends);
}

Node *kan_form(K *k, const Spine *s) {
  int coe = named(s, "coe"), fill = named(s, "fill");
  int transport = named(s, "transport"), hom = named(s, "hcomp");
  Node *family, *base, *sys = NULL, *from = k->zero, *to = k->one;
  if (!coe && !fill && !transport && !hom && !named(s, "comp")) return NULL;
  if (!arity(k, s, transport ? 2 : coe || fill ? 4 : 3)) return &k->error;
  if (hom) {
    uint64_t saved = k->touched, captured;
    Node *a;
    k->touched = 0;
    a = as_type(k, s->arg[0]);
    captured = k->touched;
    k->touched = saved | captured;
    if (captured)
      return fail(k, "CUBE_CAPTURE", "a Kan family cannot capture affine data");
    if (head(k, a->ty)->tag != K_U) return fail(k, "CUBE_TYPE", "hcomp needs a type");
    family = lam(k, var(k, k->dim), a);
  } else family = motive(k, s->arg[0]);
  if (!coe && !transport && affine_family(k, family->b))
    return fail(k, "CUBE_AFFINE", "affine families permit transport only");
  if (coe) {
    from = elab(k, s->arg[1], k->dim);
    to = elab(k, s->arg[2], k->dim);
  } else if (fill) to = elab(k, s->arg[3], k->dim);
  base = elab(k, s->arg[coe ? 3 : 1], app(k, family, from));
  if (!coe && !transport && good(k)) sys = system_of(k, s->arg[2], family, base);
  return composition(k, family, base, sys, from, to);
}

int depends(K *k, Node *n, Node *x) {
  int found;
  if (!n || n->newest < x->number || !(n->support & (UINT64_C(1) << (x->number % 64)))) return 0;
  if (n->tag == K_VAR) return n->number == x->number;
  if (!enter_cube(k)) return 1;
  found = ((n->tag == K_PI || n->tag == K_SIGMA || n->tag == K_LAM || n->tag == K_ONCE) &&
           depends(k, n->a->ty, x)) || depends(k, n->a, x) || depends(k, n->b, x) ||
          depends(k, n->c, x) || depends(k, n->d, x);
  k->depth--;
  return found;
}

static int fixed_tubes(K *k, Node *sys, Node *base) {
  Node *constant;
  if (!sys) return 1;
  constant = lam(k, var(k, k->dim), base);
  for (; sys && good(k); sys = sys->c)
    if (!under(k, sys->a, sys->b, constant)) return 0;
  return good(k);
}

/* Apply a typed elimination to each tube. Its argument has the
   required type on that face only. Keep the restriction in place
   until the face is known before reducing the elimination. */
Node *map_tubes(K *k, Node *box, Node *family, Tag op, Node *arg, Node *sides) {
  Node *i = family->a;
  for (Node *p = box->c; p && good(k); p = p->c) {
    Node *v, *mapped;
    if (under(k, k->top, p->a, k->bot)) continue;
    v = app(k, p->b, i);
    mapped = op == K_UNGLUE ? node(k, op, family->b, arg, v, NULL, NULL)
                             : node(k, op, family->b, v, arg, NULL, NULL);
    sides = node(k, K_TUBE, k->kind, p->a, lam(k, i, mapped), sides, NULL);
  }
  return sides;
}

/* Coercion is contravariant in the domain of a function. Pull the
   argument back along the family, with the result following it. */
static Node *move_function(K *k, Node *n, Node *fn) {
  Node *i = n->a->a, *r = n->d->a, *s = n->d->b;
  Node *j = var(k, k->dim);
  Node *domain = lam(k, j, inst(k, fn->a->ty, i, j));
  Node *y = var(k, app(k, domain, s));
  Node *x = composition(k, domain, y, NULL, s, i);
  Node *result = lam(k, i, inst(k, fn->b, fn->a, x));
  Node *v = app(k, n->b, inst(k, x, i, r));
  Node *sys = map_tubes(k, n, result, K_APP, x, NULL);
  return lam(k, y, composition(k, result, v, sys, r, s));
}

static Node *move_pair(K *k, Node *n, Node *sigma) {
  Node *i = n->a->a, *r = n->d->a, *s = n->d->b;
  Node *j = var(k, k->dim);
  Node *domain = lam(k, j, inst(k, sigma->a->ty, i, j));
  Node *first = map_tubes(k, n, domain, K_FST, NULL, NULL);
  Node *x = composition(k, domain, projection(k, n->b, 0), first, r, i);
  Node *fiber = lam(k, i, inst(k, sigma->b, sigma->a, x));
  Node *second = map_tubes(k, n, fiber, K_SND, NULL, NULL);
  Node *y = composition(k, fiber, projection(k, n->b, 1), second, r, s);
  return node(k, K_PAIR, n->ty, inst(k, x, i, s), y, NULL, NULL);
}

/* A path has two fixed sides in the new dimension j. The tubes
   supply them at every stage of the move, including in PathP. */
static Node *move_path(K *k, Node *n, Node *p) {
  Node *i = n->a->a, *j = var(k, k->dim);
  Node *family = lam(k, i, app(k, p->a, j));
  Node *zero = node(k, K_AT0, k->face, j, NULL, NULL, NULL);
  Node *one = node(k, K_AT1, k->face, j, NULL, NULL, NULL);
  Node *right = node(k, K_TUBE, k->kind, one, lam(k, i, p->c), NULL, NULL);
  Node *sides = node(k, K_TUBE, k->kind, zero, lam(k, i, p->b), right, NULL);
  Node *sys = map_tubes(k, n, family, K_AT, j, sides);
  Node *v = composition(k, family, path_at(k, n->b, j), sys, n->d->a, n->d->b);
  return line(k, n->ty, lam(k, j, v));
}

static Node *move_constructor(K *k, Node *n, Node *body) {
  Node *i = n->a->a, *r = n->d->a, *s = n->d->b;
  Node *v = head(k, n->b);
  if (body->tag == K_TRUNC && v->tag == K_SQUASH) {
    Node *x = composition(k, n->a, v->a, NULL, r, s);
    Node *y = composition(k, n->a, v->b, NULL, r, s);
    return node(k, K_SQUASH, n->ty, x, y, v->c, NULL);
  }
  if ((body->tag == K_SUM && (v->tag == K_INL || v->tag == K_INR)) ||
      (body->tag == K_TRUNC && v->tag == K_INC)) {
    Node *family = lam(k, i, v->tag == K_INR ? body->b : body->a);
    Node *x = composition(k, family, v->a, NULL, r, s);
    return node(k, v->tag, n->ty, x, NULL, NULL, NULL);
  }
  return NULL;
}

Node *kan_step(K *k, Node *n) {
  Node *p, *family = n->a, *from = n->d->a, *to = n->d->b;
  int any = 0;
  if (under(k, k->top, from, to)) return n->b;
  for (p = n->c; p && good(k); p = p->c) {
    World w = {0};
    Form f = faces(k, &w, p->a);
    if (form_eq(f, form_const(1))) return app(k, p->b, to);
    if (f.n) any = 1;
  }
  if (!good(k)) return n;
  {
    Node *body = head(k, family->b);
    /* Compare at a fresh, still open dimension. Endpoint equality
       alone would incorrectly erase transport along a loop. */
    int fixed = !depends(k, body, family->a) ||
                under(k, k->top, body, inst(k, body, family->a, k->zero));
    if (fixed && (!any || fixed_tubes(k, n->c, n->b))) return n->b;
    if (!good(k)) return n;
    if (n->c && !any) return composition(k, family, n->b, NULL, from, to);
    {
      Node tmp = *n;
      Node *box = n;
      uint64_t id = family->a->number, mask = UINT64_C(1) << (id % 64);
      if ((from->newest >= id && (from->support & mask)) ||
          (to->newest >= id && (to->support & mask)) ||
          (n->b->newest >= id && (n->b->support & mask)) ||
          (n->c && n->c->newest >= id && (n->c->support & mask))) {
        Node *fresh = var(k, k->dim);
        body = head(k, inst(k, body, family->a, fresh));
        tmp.a = lam(k, fresh, body);
        box = &tmp;
      }
      if (!good(k)) return n;
      if (body->tag == K_GLUE) {
        Node *moved = glue_transport(k, box, body);
        if (moved) return moved;
      }
      if (body->tag == K_PI) return move_function(k, box, body);
      if (body->tag == K_SIGMA && !affine(k, body)) return move_pair(k, box, body);
      if (body->tag == K_PATH) return move_path(k, box, body);
      if (!any && (body->tag == K_SUM || body->tag == K_TRUNC)) {
        Node *moved = move_constructor(k, box, body);
        if (moved) return moved;
      }
    }
  }
  return n;
}

static Node *extent(K *k, Node *sys) {
  Node *r = k->bot;
  for (; sys && good(k); sys = sys->c)
    r = node(k, K_CUP, k->face, r, sys->a, NULL, NULL);
  return r;
}

/* A partial element is determined by its extent and its values on a
   common refinement. List order and a split of one face do not matter. */
int same_system(K *k, Node *a, Node *b) {
  Node *p, *q;
  if (a == b) return 1;
  if (!under(k, k->top, extent(k, a), extent(k, b))) return 0;
  for (p = a; p && good(k); p = p->c) for (q = b; q && good(k); q = q->c) {
    if (!under(k, intersect(k, p->a, q->a), p->b, q->b)) return 0;
  }
  return good(k);
}
