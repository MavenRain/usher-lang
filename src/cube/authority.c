#include "cube/authority.h"
#include "cube/values.h"
#include <string.h>

int authority_name(const char *s, size_t length) {
  static const char *const names[] = {
    "TicketBook?", "startBook?", "checkedTicket?", "nextUse?", "spentUses?",
    "spendTicket?", "useIndex?", "pinGuard?", "pinOf?", "ticketPins?", "issueCut?", "issuedAt?"
  };
  for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
    if (strlen(names[i]) == length && !memcmp(s, names[i], length)) return 1;
  return 0;
}

static Node *list(K *k, Node *a) {
  return node(k, K_LIST, k->u[0], a, NULL, NULL, NULL);
}

static Node *sum(K *k, Node *a, Node *b) {
  return node(k, K_SUM, k->u[0], a, b, NULL, NULL);
}

static Node *empty(K *k, Node *a) {
  return node(k, K_NIL, list(k, a), a, NULL, NULL, NULL);
}

static Node *path(K *k, Node *ty, Node *a, Node *b) {
  return path_type(k, lam(k, var(k, k->dim), ty), a, b);
}

/* The ordinary S5 types. No lookup by a source spelling. In particular,
   changing a name in the store cannot change the meaning of a field. */
static void shapes(K *k) {
  Node *t = k->target, *targets = list(k, t);
  Node *site = product(k, identifier(k, 3), identifier(k, 4));
  Node *place = product(k, site, product(k, identifier(k, 5), identifier(k, 6)));
  Node *xy = product(k, k->nat, k->nat);
  Node *view = product(k, k->flag, product(k, identifier(k, 13), product(k, xy, xy)));
  Node *text = list(k, finite(k, number(k, 1112064)));
  Node *run = identifier(k, 7);
  Node *content = product(k, text, optional(k, run));
  Node *surface = product(k, place, product(k, k->flag, product(k, view, content)));
  Node *row = product(k, t, surface);
  Node *notice = sum(k, identifier(k, 10), product(k, t, identifier(k, 11)));
  Node *state, *event;
  k->route = sum(k, k->unit, sum(k, identifier(k, 9), sum(k, t, targets)));
  k->rows = list(k, row);
  state = product(k, k->rows, product(k, k->route, identifier(k, 8)));
  k->ledger = product(k, state, targets);
  event = sum(k, row, sum(k, t, sum(k, row, sum(k, k->route, sum(k, t, notice)))));
  k->events = list(k, event);
  k->pin = sum(k, run, product(k, run, identifier(k, 23)));
}

static Node *read_replay(K *k, const Term *arg) {
  return elab(k, arg, pi(k, var(k, k->events), optional(k, k->ledger)));
}

/* The two indices are actual terms. A book for a different replay
   procedure or live map test cannot stand in for this one. */
static Node *book_type(K *k, const Spine *s) {
  Node *replay = read_replay(k, s->arg[0]);
  Node *live = elab(k, s->arg[1], pi(k, var(k, k->rows), pi(k, var(k, k->target), k->flag)));
  return node(k, K_BOOK_TYPE, k->aff[0], replay, live, NULL, NULL);
}

static Node *history(K *k, Node *replay) {
  Node *log = var(k, k->events), *ledger = var(k, k->ledger);
  Node *maybe = optional(k, k->ledger);
  Node *ok = path(k, maybe, app(k, replay, log), option_value(k, maybe, ledger));
  Node *inner = node(k, K_SIGMA, k->u[0], ledger, ok, NULL, NULL);
  return node(k, K_SIGMA, k->u[0], log, inner, NULL, NULL);
}

static Node *single(K *k, Node *t) {
  Node *routes = k->route->b;
  Node *one = node(k, K_INL, routes->b, t, NULL, NULL, NULL);
  Node *terminal = node(k, K_INR, routes, one, NULL, NULL, NULL);
  return node(k, K_INR, k->route, terminal, NULL, NULL, NULL);
}

static Node *observe(K *k, Tag tag, Node *type, Node *x) {
  return node(k, tag, type, x, NULL, NULL, NULL);
}

static Node *cut_route(K *k, Node *cut) {
  Node *state = projection(k, projection(k, cut, 1), 0);
  return projection(k, projection(k, state, 1), 0);
}

static Node *issued_at(K *k, Node *w, Node *t) {
  Node *cut = observe(k, K_ISSUE_CUT, product(k, k->events, k->ledger), w);
  return path(k, k->route, cut_route(k, cut), single(k, t));
}

static Node *start(K *k, const Spine *s) {
  Node *ty = head(k, as_type(k, s->arg[0]));
  Node *result, *fn, *first, *initial;
  if (ty->tag != K_BOOK_TYPE) return fail(k, "CUBE_TYPE", "expected a ticket book type");
  /* The initial state only enters a reusable function. The result is
     ordinary. Neither a book nor a live closure can leave with it. */
  result = elab(k, s->arg[1], k->u[0]);
  fn = elab(k, s->arg[2], pi(k, var(k, ty), result));
  first = observe(k, K_NONCE, k->use, empty(k, k->unit));
  initial = node(k, K_BOOK, ty, first, empty(k, k->use), NULL, NULL);
  return app(k, fn, initial);
}

static Node *issue(K *k, Node *book, Node *ty, const Spine *s) {
  Node *t = elab(k, s->arg[1], k->target);
  Node *h = elab(k, s->arg[2], history(k, ty->a));
  Node *ledger = projection(k, projection(k, h, 1), 0);
  Node *st = projection(k, ledger, 0);
  Node *route = projection(k, projection(k, st, 1), 0);
  Node *live = app(k, app(k, ty->b, projection(k, st, 0)), t);
  Node *at = elab(k, s->arg[3], path(k, k->route, route, single(k, t)));
  Node *yes = node(k, K_YES, k->flag, NULL, NULL, NULL, NULL);
  Node *present = elab(k, s->arg[4], path(k, k->flag, live, yes));
  Node *ticket = observe(k, K_TICKET, k->aff[0], t);
  Node *id = observe(k, K_NEXT_USE, k->use, book);
  Node *w = node(k, K_ISSUED, ticket, id, h, at, present);
  Node *marks = list(k, k->unit);
  Node *star = node(k, K_STAR, k->unit, NULL, NULL, NULL, NULL);
  Node *index = observe(k, K_USE_INDEX, marks, id);
  Node *next = observe(k, K_NONCE, k->use, node(k, K_CONS, marks, star, index, NULL, NULL));
  Node *after = node(k, K_BOOK, ty, next, observe(k, K_SPENT, list(k, k->use), book), NULL, NULL);
  Node *pair = node(k, K_SIGMA, k->aff[0], var(k, ty), ticket, NULL, NULL);
  return node(k, K_PAIR, pair, after, w, NULL, NULL);
}

static Node *spend(K *k, Node *book, Node *ty, const Term *arg) {
  Node *w = elab(k, arg, NULL);
  Node *ids = list(k, k->use), *id, *used;
  if (head(k, w->ty)->tag != K_TICKET) return fail(k, "CUBE_TYPE", "expected a ticket");
  id = observe(k, K_USE, k->use, w);
  used = node(k, K_CONS, ids, id, observe(k, K_SPENT, ids, book), NULL, NULL);
  return node(k, K_BOOK, ty, observe(k, K_NEXT_USE, k->use, book), used, NULL, NULL);
}

/* Check the provider report for either pin at its observed cut. In the
   prompt case the run comes from the pair, never from a second key. */
static Node *guard(K *k, const Spine *s) {
  Node *hist = history(k, read_replay(k, s->arg[0]));
  Node *maybe = optional(k, k->pin->a);
  Node *report = elab(k, s->arg[1], pi(k, var(k, k->target), pi(k, var(k, hist), maybe)));
  Node *t = elab(k, s->arg[2], k->target);
  Node *h = elab(k, s->arg[3], hist);
  Node *key = elab(k, s->arg[4], k->pin);
  Node *r = var(k, k->pin->a), *q = var(k, k->pin->b);
  Node *run = node(k, K_CASE, k->pin->a, key, lam(k, r, r), lam(k, q, projection(k, q, 0)), NULL);
  Node *expected = path(k, maybe, app(k, app(k, report, t), h), option_value(k, maybe, run));
  Node *witness = elab(k, s->arg[5], expected);
  return node(k, K_PIN, observe(k, K_GUARD, k->u[0], t), key, h, witness, report);
}

Node *authority_form(K *k, const Spine *s) {
  Node *v, *ty;
  int mint, burn;
  if (!authority_name(s->name, strlen(s->name))) return NULL;
  if (!k->events) shapes(k);
  if (named(s, "TicketBook?")) return arity(k, s, 2) ? book_type(k, s) : &k->error;
  if (named(s, "startBook?")) return arity(k, s, 3) ? start(k, s) : &k->error;
  if (named(s, "pinGuard?")) return arity(k, s, 6) ? guard(k, s) : &k->error;
  if (named(s, "pinOf?")) {
    if (!arity(k, s, 1)) return &k->error;
    v = elab(k, s->arg[0], NULL);
    if (head(k, v->ty)->tag != K_GUARD) return fail(k, "CUBE_TYPE", "expected a guard");
    return observe(k, K_PIN_OF, k->pin, v);
  }
  if (named(s, "useIndex?")) {
    if (!arity(k, s, 1)) return &k->error;
    return observe(k, K_USE_INDEX, list(k, k->unit), elab(k, s->arg[0], k->use));
  }
  mint = named(s, "checkedTicket?");
  burn = named(s, "spendTicket?");
  if (!arity(k, s, mint ? 5 : burn ? 2 : 1)) return &k->error;
  if (!mint && !burn) k->spec++;
  v = elab(k, s->arg[0], NULL);
  if (!mint && !burn) k->spec--;
  ty = head(k, v->ty);
  if (named(s, "ticketPins?") || named(s, "issueCut?") || named(s, "issuedAt?")) {
    if (ty->tag != K_TICKET) return fail(k, "CUBE_TYPE", "expected a ticket");
    if (named(s, "ticketPins?")) return observe(k, K_PINS, list(k, k->pin), v);
    if (named(s, "issuedAt?")) return observe(k, K_ISSUED_AT, issued_at(k, v, ty->a), v);
    return observe(k, K_ISSUE_CUT, product(k, k->events, k->ledger), v);
  }
  if (ty->tag != K_BOOK_TYPE) return fail(k, "CUBE_TYPE", "expected a ticket book");
  if (mint) return issue(k, v, ty, s);
  if (burn) return spend(k, v, ty, s->arg[1]);
  if (named(s, "nextUse?")) return observe(k, K_NEXT_USE, k->use, v);
  if (named(s, "spentUses?")) return observe(k, K_SPENT, list(k, k->use), v);
  return fail(k, "CUBE_NAME", "unknown ticket book operation");
}

Node *authority_step(K *k, Node *n) {
  Node *v = head(k, n->a);
  if (n->tag == K_ISSUED_AT) {
    if (v->tag == K_ISSUED) return v->c;
    if (v->tag == K_REQUIRE) return observe(k, K_ISSUED_AT, n->ty, v->a);
    if (v->tag == K_COMP && !v->c && head(k, v->a->b)->tag == K_TICKET) {
      /* The cut is invariant. The right endpoint is indexed. Use
         the same family and segment as the move, including for coe. */
      Node *i = var(k, k->dim);
      Node *ticket = head(k, app(k, v->a, i));
      Node *family = lam(k, i, issued_at(k, v->b, ticket->a));
      Node *old = observe(k, K_ISSUED_AT, app(k, family, v->d->a), v->b);
      return composition(k, family, old, NULL, v->d->a, v->d->b);
    }
  }
  if (n->tag == K_USE_INDEX && v->tag == K_NONCE) return v->a;
  if (n->tag == K_NEXT_USE && v->tag == K_BOOK) return v->a;
  if (n->tag == K_SPENT && v->tag == K_BOOK) return v->b;
  if (n->tag == K_PIN_OF && v->tag == K_PIN) return v->a;
  if (n->tag == K_PIN_OF && v->tag == K_COMP && !v->c && head(k, v->a->b)->tag == K_GUARD)
    return observe(k, K_PIN_OF, k->pin, v->b);
  return n;
}
