#include "cube/term.h"

int affine(K *k, Node *ty) { return ty && ty->ty && head(k, ty->ty)->tag == K_AFF; }

/* The two universes are disjoint. A reusable function has no live
   captures. Its argument and return type may each be affine. */
Node *sort_of(K *k, Node *a, Node *b, Tag tag) {
  Node *left, *right;
  unsigned level;
  if (!a || !b) return fail(k, "CUBE_TYPE", "expected a type");
  if (!a->ty || !b->ty) return k->kind;
  left = head(k, a->ty);
  right = head(k, b->ty);
  if ((left->tag != K_U && left->tag != K_AFF) ||
      (right->tag != K_U && right->tag != K_AFF)) return k->kind;
  level = (unsigned)(left->number > right->number ? left->number : right->number);
  if (level >= 4) return fail(k, "CUBE_LEVEL", "object universe too large");
  if (tag == K_ONCE || (tag != K_PI && (left->tag == K_AFF || right->tag == K_AFF)))
    return k->aff[level];
  return k->u[level];
}

Node *once(K *k, Node *x, Node *b) {
  Node *sort = sort_of(k, x->ty, b, K_ONCE);
  if (sort->tag != K_AFF) return fail(k, "CUBE_TYPE", "Once needs two object types");
  return node(k, K_ONCE, sort, x, b, NULL, NULL);
}

/* One use of a dependent pair opens both fields. The callback is
   checked as two nested one-use functions. */
static Node *split_pair(K *k, const Spine *s, Node *hint) {
  Node *p, *sigma, *x, *y, *fn;
  if (!arity(k, s, 2)) return &k->error;
  p = elab(k, s->arg[0], NULL);
  sigma = head(k, p->ty);
  if (!hint || sigma->tag != K_SIGMA)
    return fail(k, "CUBE_TYPE", "split needs a dependent pair and an expected result");
  x = var(k, sigma->a->ty);
  y = var(k, inst(k, sigma->b, sigma->a, x));
  fn = elab(k, s->arg[1], once(k, x, once(k, y, hint)));
  return app(k, app(k, fn, projection(k, p, 0)), projection(k, p, 1));
}

static Node *ticket_op(K *k, const Spine *s) {
  int require = named(s, "require"), data = named(s, "ticketData");
  Node *w, *ticket, *guard;
  if (!arity(k, s, require ? 2 : 1)) return &k->error;
  if (!require) k->spec++;
  w = elab(k, s->arg[require ? 1 : 0], NULL);
  if (!require) k->spec--;
  ticket = head(k, w->ty);
  if (ticket->tag != K_TICKET) return fail(k, "CUBE_TYPE", "expected an indexed ticket");
  if (!require) return node(k, data ? K_DATA : K_USE, data ? k->data : k->use, w, NULL, NULL, NULL);
  guard = node(k, K_GUARD, k->u[0], ticket->a, NULL, NULL, NULL);
  return node(k, K_REQUIRE, ticket, w, elab(k, s->arg[0], guard), NULL, NULL);
}

Node *affine_form(K *k, const Spine *s, Node *hint) {
  Node *v = NULL, *a, *b;
  if (named(s, "Aff")) {
    if (!arity(k, s, 1)) return &k->error;
    if (s->arg[0]->kind != TERM_NAT || s->arg[0]->nat > 2)
      return fail(k, "CUBE_LEVEL", "expected Aff 0, Aff 1 or Aff 2");
    return k->aff[s->arg[0]->nat];
  }
  if (named(s, "Target")) v = k->target;
  if (named(s, "UseId")) v = k->use;
  if (named(s, "TicketData")) v = k->data;
  if (named(s, "Failure")) v = k->failure;
  if (v) return arity(k, s, 0) ? v : &k->error;
  if (named(s, "Once")) {
    if (!arity(k, s, 2)) return &k->error;
    a = as_type(k, s->arg[0]);
    b = as_type(k, s->arg[1]);
    return once(k, var(k, a), b);
  }
  if (named(s, "Ticket") || named(s, "Guard")) {
    int ticket = named(s, "Ticket");
    if (!arity(k, s, 1)) return &k->error;
    v = elab(k, s->arg[0], k->target);
    return node(k, ticket ? K_TICKET : K_GUARD, ticket ? k->aff[0] : k->u[0], v, NULL, NULL, NULL);
  }
  if (named(s, "Result") || named(s, "Act")) {
    if (!arity(k, s, 1)) return &k->error;
    a = as_type(k, s->arg[0]);
    if (named(s, "Act")) return node(k, K_ACT, a->ty, a, NULL, NULL, NULL);
    return node(k, K_SUM, sort_of(k, k->failure, a, K_SUM), k->failure, a, NULL, NULL);
  }
  if (named(s, "require") || named(s, "useId") || named(s, "ticketData"))
    return ticket_op(k, s);
  if (named(s, "split")) return split_pair(k, s, hint);
  return NULL;
}

Node *observe_step(K *k, Node *n) {
  Node *w = head(k, n->a);
  if (w->tag == K_COMP && !w->c && head(k, w->a->b)->tag == K_TICKET)
    return node(k, n->tag, n->ty, w->b, NULL, NULL, NULL);
  if (w->tag == K_REQUIRE) {
    if (n->tag == K_USE || n->tag == K_ISSUE_CUT)
      return node(k, n->tag, n->ty, w->a, NULL, NULL, NULL);
    if (n->tag == K_PINS) {
      Node *pin = node(k, K_PIN_OF, k->pin, w->b, NULL, NULL, NULL);
      Node *rest = node(k, K_PINS, n->ty, w->a, NULL, NULL, NULL);
      return node(k, K_CONS, n->ty, pin, rest, NULL, NULL);
    }
  }
  if (w->tag == K_ISSUED) {
    if (n->tag == K_USE) return w->a;
    if (n->tag == K_PINS) return node(k, K_NIL, n->ty, k->pin, NULL, NULL, NULL);
    if (n->tag == K_ISSUE_CUT) {
      Node *log = projection(k, w->b, 0);
      Node *ledger = projection(k, projection(k, w->b, 1), 0);
      return node(k, K_PAIR, n->ty, log, ledger, NULL, NULL);
    }
  }
  return n;
}
