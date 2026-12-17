#ifndef USHER_CUBE_VALUES_H
#define USHER_CUBE_VALUES_H

#include "cube/term.h"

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

static Node *optional(K *k, Node *a) {
  return node(k, K_SUM, sort_of(k, k->unit, a, K_SUM), k->unit, a, NULL, NULL);
}

static Node *option_value(K *k, Node *type, Node *value) {
  if (value) return node(k, K_INR, type, value, NULL, NULL, NULL);
  return node(k, K_INL, type, node(k, K_STAR, k->unit, NULL, NULL, NULL, NULL),
              NULL, NULL, NULL);
}

static inline Node *code(K *k, Node *ty, uint64_t index) {
  Node *c = node(k, K_CODE, ty, ty == k->failure ? ty : ty->a, NULL, NULL, NULL);
  if (good(k)) c->number = index;
  return c;
}

#endif
