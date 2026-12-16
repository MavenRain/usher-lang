#include "cube/term.h"

/* Glue B phi A e has a total base B. On phi, A is a type and
   e identifies its fibers with B. Outside phi no such data are used. */
static Node *glued_type(K *k, const Spine *s) {
  Node *b, *u, *face, *a, *e, *old = k->assume;
  uint64_t saved, captured;
  if (!arity(k, s, 4)) return &k->error;
  saved = k->touched;
  k->touched = 0;
  b = as_type(k, s->arg[0]);
  u = head(k, b->ty);
  if (u->tag != K_U) {
    k->touched = saved | k->touched;
    return fail(k, "CUBE_TYPE", "Glue needs an ordinary universe");
  }
  face = elab(k, s->arg[1], k->face);
  k->assume = intersect(k, old, face);
  a = elab(k, s->arg[2], b->ty);
  e = elab(k, s->arg[3], equivalence_in(k, a, b, u));
  k->assume = old;
  captured = k->touched;
  k->touched = saved | captured;
  if (captured)
    return fail(k, "CUBE_CAPTURE", "Glue cannot capture affine data");
  return node(k, K_GLUE, b->ty, b, face, a, e);
}

static Node *glued_value(K *k, const Spine *s, int intro) {
  Node *g, *a, *b, *map, *old = k->assume;
  uint64_t saved, captured;
  if (!arity(k, s, intro ? 3 : 2)) return &k->error;
  saved = k->touched;
  k->touched = 0;
  g = as_type(k, s->arg[0]);
  captured = k->touched;
  k->touched = saved | captured;
  if (captured)
    return fail(k, "CUBE_CAPTURE", "Glue cannot capture affine data");
  if (g->tag != K_GLUE) return fail(k, "CUBE_TYPE", "supply the Glue type with its face");
  if (!intro) return node(k, K_UNGLUE, g->a, g, elab(k, s->arg[1], g), NULL, NULL);
  b = elab(k, s->arg[1], g->a);
  k->assume = intersect(k, old, g->b);
  a = elab(k, s->arg[2], g->c);
  /* Formation checked this map on the extent. Project it only after
     restriction, since its type may have a different shape elsewhere. */
  map = node(k, K_FST, pi(k, var(k, g->c), g->a), g->d, NULL, NULL, NULL);
  if (!equal(k, node(k, K_APP, g->a, map, a, NULL, NULL), b))
    fail(k, "CUBE_GLUE", "the partial point does not map to the base on its face");
  k->assume = old;
  return node(k, K_GLUE_VAL, g, g, b, a, NULL);
}

static Node *ua(K *k, const Spine *s) {
  Node *a, *b, *e, *i, *face, *body, *type;
  uint64_t saved, captured;
  if (!arity(k, s, 3)) return &k->error;
  saved = k->touched;
  k->touched = 0;
  a = as_type(k, s->arg[0]);
  if (head(k, a->ty)->tag != K_U) {
    k->touched = saved | k->touched;
    return fail(k, "CUBE_TYPE", "ua needs an ordinary universe");
  }
  b = elab(k, s->arg[1], a->ty);
  e = elab(k, s->arg[2], equivalence(k, a, b));
  captured = k->touched;
  k->touched = saved | captured;
  if (captured)
    return fail(k, "CUBE_CAPTURE", "ua cannot capture affine data");
  i = var(k, k->dim);
  face = node(k, K_AT0, k->face, i, NULL, NULL, NULL);
  body = node(k, K_GLUE, a->ty, b, face, a, e);
  type = path_type(k, lam(k, i, a->ty), a, b);
  return line(k, type, lam(k, i, body));
}

Node *glue_form(K *k, const Spine *s) {
  if (named(s, "Glue")) return glued_type(k, s);
  if (named(s, "glue")) return glued_value(k, s, 1);
  if (named(s, "unglue")) return glued_value(k, s, 0);
  if (named(s, "ua")) return ua(k, s);
  return NULL;
}

/* A fiber is a dependent pair of a preimage and a path. */
static Node *inverse(K *k, Node *e, Node *y) {
  Node *fiber = app(k, projection(k, e, 1), y);
  return projection(k, projection(k, fiber, 0), 0);
}

static int is_equiv_node(K *k, Node *e) {
  Node *ty = e && e->ty ? head(k, e->ty) : NULL;
  Node *contr_pi, *contr, *center_ty;
  if (!good(k) || !ty || ty->tag != K_SIGMA) return 0;
  if (!ty->a || !ty->a->ty || head(k, ty->a->ty)->tag != K_PI) return 0;
  contr_pi = head(k, inst(k, ty->b, ty->a, node(k, K_FST, ty->a->ty, e, NULL, NULL, NULL)));
  if (!good(k) || contr_pi->tag != K_PI) return 0;
  contr = head(k, contr_pi->b);
  if (!good(k) || contr->tag != K_SIGMA) return 0;
  center_ty = head(k, contr->a->ty);
  return good(k) && center_ty->tag == K_SIGMA;
}

static int identity_maps(K *k, Node *type, Node *e) {
  Node *x;
  if (!is_equiv_node(k, e)) return 0;
  x = var(k, type);
  return under(k, k->top, app(k, projection(k, e, 0), x), x) &&
         under(k, k->top, inverse(k, e, x), x);
}

/* Only look at the partial type and equivalence on their extent.
   Both directions must compute to identity before dropping the face. */
static int regular(K *k, Node *g) {
  return under(k, g->b, g->a, g->c) && restrictions(k, g->b, g->a, g->d, identity_maps);
}

Node *glue_step(K *k, Node *n) {
  Node *g = n->tag == K_GLUE ? n : n->a;
  World w = {0};
  Form face = faces(k, &w, g->b);
  int full = form_eq(face, form_const(1));
  if (n->tag == K_UNGLUE) {
    Node *v;
    /* At a full face the argument has type A. It may have been
       introduced with a completely different equivalence. */
    if (full) return app(k, projection(k, g->d, 0), n->b);
    if (!face.n || regular(k, g)) return n->b;
    v = head(k, n->b);
    if (v->tag == K_GLUE_VAL && under(k, k->top, g, v->a)) return v->b;
  } else {
    if (full) return n->c;
    if (!face.n || regular(k, g)) return n->tag == K_GLUE ? g->a : n->b;
    if (n->tag == K_GLUE_VAL) {
      Node *v = head(k, n->b);
      if (v->tag == K_UNGLUE && under(k, k->top, g, v->a) &&
          under(k, g->b, v->b, n->c)) return v->b;
    }
  }
  return n;
}

/* Leaving the glued face first unglues the source. Then compose in
   the base family. The equivalence is instantiated at the source. */
Node *glue_transport(K *k, Node *n, Node *g) {
  Node *i = n->a->a;
  Node *r = n->d->a, *s = n->d->b;
  Node *start = inst(k, g, i, r);
  Node *end = inst(k, g, i, s);
  Node *base = lam(k, i, g->a);
  Node *mapped = node(k, K_UNGLUE, start->a, start, n->b, NULL, NULL);
  Node *moved;
  if (under(k, k->top, end->b, k->bot)) {
    Node *sys = map_tubes(k, n, base, K_UNGLUE, g, NULL);
    return composition(k, base, mapped, sys, r, s);
  }
  if (n->c) return NULL;
  moved = composition(k, base, mapped, NULL, r, s);
  if (under(k, k->top, start->b, k->bot) && under(k, k->top, end->b, k->top))
    return inverse(k, end->d, moved);
  /* In a line built by ua the partial point and both types are fixed.
     Keep the point on the residual face and the image off it. */
  if (under(k, k->top, start->b, k->top) && !depends(k, g->a, i) &&
      !depends(k, g->c, i) && !depends(k, g->d, i))
    return node(k, K_GLUE_VAL, end, end, moved, n->b, NULL);
  return NULL;
}
