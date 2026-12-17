#include "cube/embed.h"
#include "cube/score.h"
#include "cube/values.h"
#include <string.h>

int embedding_name(const char *s, size_t length) {
  static const char *const names[] = {
    "Q15Vector?", "Q15Values?", "q15Decode?", "q15Coords?", "q15At?",
    "q15Score?", "q15Bytes?", "max?"
  };
  for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
    if (strlen(names[i]) == length && !memcmp(s, names[i], length)) return 1;
  return 0;
}

static Node *bound(K *k, uint64_t n) {
  return finite(k, number(k, n));
}

static Node *sequence(K *k, uint64_t n) {
  return node(k, K_LIST, k->u[0], bound(k, n), NULL, NULL, NULL);
}

/* Match the ordinary descriptor in embedding/space.lang. Only a
   dimension predecessor in Fin 4096 can reach the decoder. */
static Node *space_type(K *k) {
  Node *model = product(k, identifier(k, 17), identifier(k, 12));
  Node *text = sequence(k, 1112064);
  Node *recipes = product(k, text, text);
  Node *options = product(k, identifier(k, 19), identifier(k, 20));
  Node *rule = product(k, options, bound(k, 1));
  return product(k, bound(k, Q15_LIMIT), product(k, model, product(k, recipes, rule)));
}

static Node *role_type(K *k) {
  Node *marker = pi(k, var(k, bound(k, 21)), k->unit);
  return product(k, marker, bound(k, 2));
}

static Node *indexed(K *k, const Term *arg, Node *ty) {
  uint64_t saved = k->touched;
  k->touched = 0;
  Node *value = elab(k, arg, ty);
  if (k->touched) fail(k, "CUBE_CAPTURE", "a vector index cannot use affine data");
  k->touched |= saved;
  return good(k) ? value : &k->error;
}

static int role_is(K *k, Node *role, unsigned n) {
  Node *side = head(k, projection(k, role, 1));
  return side->tag == K_CODE && side->number == n;
}

static Node *score_form(K *k, const Spine *s) {
  if (!arity(k, s, 2)) return &k->error;
  Node *u = elab(k, s->arg[0], NULL);
  Node *v = elab(k, s->arg[1], NULL);
  Node *x = head(k, u->ty), *y = head(k, v->ty);
  if (x->tag != K_VECTOR || y->tag != K_VECTOR ||
      !role_is(k, x->b, 0) || !role_is(k, y->b, 1) || !equal(k, x->a, y->a))
    return fail(k, "CUBE_TYPE", "expected a query and a document in the same space");
  return node(k, K_SCORE, bound(k, Q15_CODES), u, v, x->a, NULL);
}

Node *embedding_form(K *k, const Spine *s) {
  if (named(s, "Q15Vector?") || named(s, "q15Decode?")) {
    int decode = named(s, "q15Decode?");
    if (!arity(k, s, decode ? 3 : 2)) return &k->error;
    Node *space = indexed(k, s->arg[0], space_type(k));
    Node *role = indexed(k, s->arg[1], role_type(k));
    Node *ty = node(k, K_VECTOR, k->u[0], space, role, NULL, NULL);
    if (!decode) return ty;
    Node *input = elab(k, s->arg[2], sequence(k, 256));
    return node(k, K_DECODE, optional(k, ty), space, role, input, NULL);
  }
  if (named(s, "Q15Values?")) {
    if (!arity(k, s, 1)) return &k->error;
    Node *size = indexed(k, s->arg[0], bound(k, Q15_LIMIT));
    return node(k, K_VALUES, k->u[0], size, NULL, NULL, NULL);
  }
  if (named(s, "q15Coords?")) {
    if (!arity(k, s, 1)) return &k->error;
    Node *v = elab(k, s->arg[0], NULL);
    Node *t = head(k, v->ty);
    if (t->tag != K_VECTOR) return fail(k, "CUBE_TYPE", "expected a validated vector");
    Node *ty = node(k, K_VALUES, k->u[0], projection(k, t->a, 0), NULL, NULL, NULL);
    return node(k, K_COORDS, ty, v, t->a, t->b, NULL);
  }
  if (named(s, "q15At?")) {
    if (!arity(k, s, 2)) return &k->error;
    Node *v = elab(k, s->arg[0], NULL);
    Node *t = head(k, v->ty);
    if (t->tag != K_VALUES) return fail(k, "CUBE_TYPE", "expected validated coordinates");
    Node *i = elab(k, s->arg[1], k->nat);
    return node(k, K_WORD_AT, optional(k, bound(k, 65536)), v, i, t->a, NULL);
  }
  if (named(s, "q15Score?")) return score_form(k, s);
  if (named(s, "q15Bytes?")) {
    if (!arity(k, s, 1)) return &k->error;
    Node *v = elab(k, s->arg[0], sequence(k, 256));
    return node(k, K_BYTE_COUNT, k->nat, v, NULL, NULL, NULL);
  }
  if (named(s, "max?")) {
    if (!arity(k, s, 2)) return &k->error;
    Node *ty = optional(k, bound(k, Q15_CODES));
    Node *x = elab(k, s->arg[0], ty);
    Node *y = elab(k, s->arg[1], ty);
    return node(k, K_MAX, ty, x, y, NULL, NULL);
  }
  return NULL;
}

/* Canonical balanced words avoid a comparison spine of 8192 cons
   cells. The input has 1..4096 coordinates, so at most 12 splits. */
static Node *tree(K *k, const uint16_t *words, size_t size) {
  if (!good(k)) return &k->error;
  if (size == 1) {
    Node *leaf = node(k, K_WORDS, k->kind, NULL, NULL, NULL, NULL);
    if (good(k)) leaf->number = words[0];
    return leaf;
  }
  size_t half = size / 2;
  Node *left = tree(k, words, half);
  Node *right = tree(k, words + half, size - half);
  return node(k, K_WORDS, k->kind, left, right, NULL, NULL);
}

/* Charge every byte, including visits to a cached head. A neutral
   list or byte stops reduction until substitution makes it concrete. */
static Node *take_byte(K *k, Node **rest) {
  if (!enter_cube(k)) return &k->error;
  Node *list = head(k, *rest);
  if (list->tag == K_CONS) {
    *rest = list->b;
    list = head(k, list->a);
  }
  k->depth--;
  return list;
}

static Node *decode(K *k, Node *n) {
  Node *size = head(k, projection(k, n->a, 0));
  if (size->tag != K_CODE || size->number >= Q15_LIMIT) return n;
  size_t count = (size_t)size->number + 1;
  uint16_t *words = arena_alloc(k->m->arena, count * sizeof *words);
  if (!words) return fail(k, "OOM", "no room to check the coordinates");
  Node *rest = n->c;
  unsigned any = 0;
  for (size_t i = 0; i < count; i++) {
    Node *hi = take_byte(k, &rest);
    if (hi->tag == K_NIL) return option_value(k, n->ty, NULL);
    if (hi->tag != K_CODE) return n;
    Node *lo = take_byte(k, &rest);
    if (lo->tag == K_NIL) return option_value(k, n->ty, NULL);
    if (lo->tag != K_CODE) return n;
    words[i] = (uint16_t)((hi->number << 8) | lo->number);
    any |= words[i];
  }
  rest = head(k, rest);
  if (rest->tag == K_CONS) return option_value(k, n->ty, NULL);
  if (rest->tag != K_NIL) return n;
  if (!any) return option_value(k, n->ty, NULL);
  Node *ty = node(k, K_VALUES, k->u[0], size, NULL, NULL, NULL);
  Node *raw = node(k, K_VALID, ty, size, tree(k, words, count), NULL, NULL);
  Node *v = node(k, K_ENCODED, n->ty->b, n->a, n->b, raw, NULL);
  return option_value(k, n->ty, v);
}

static Node *read_word(K *k, Node *n, Node *raw) {
  Node *i = head(k, n->b);
  if (raw->tag != K_VALID || i->tag != K_NUMBER) return n;
  uint64_t count = raw->a->number + 1, index = i->number;
  if (index >= count) return option_value(k, n->ty, NULL);
  Node *word = raw->b;
  while (count > 1) {
    uint64_t half = count / 2;
    if (index < half) {
      word = word->a;
      count = half;
    } else {
      word = word->b;
      count -= half;
      index -= half;
    }
  }
  return option_value(k, n->ty, code(k, n->ty->b, word->number));
}

static void flatten(Node *t, uint16_t *words, size_t count) {
  if (count == 1) {
    words[0] = (uint16_t)t->number;
    return;
  }
  size_t half = count / 2;
  flatten(t->a, words, half);
  flatten(t->b, words + half, count - half);
}

static Node *score(K *k, Node *n, Node *u) {
  if (u->tag != K_ENCODED) return n;
  Node *v = head(k, n->b);
  if (v->tag != K_ENCODED) return n;
  size_t count = (size_t)u->c->a->number + 1;
  if (count > Q15_LIMIT || v->c->a->number != count - 1)
    return fail(k, "CUBE_TYPE", "inconsistent validated dimensions");
  uint16_t *words = arena_alloc(k->m->arena, 2 * count * sizeof *words);
  if (!words) return fail(k, "OOM", "no room to compare the coordinates");
  if (!charge_cube(k, (unsigned)count)) return &k->error;
  flatten(u->c->b, words, count);
  flatten(v->c->b, words + count, count);
  int result;
  if (!q15_similarity(words, count, words + count, count, &result))
    return fail(k, "CUBE_TYPE", "inconsistent validated coordinates");
  return code(k, n->ty, (uint64_t)(result + Q15_SCALE));
}

static Node *byte_count(K *k, Node *n, Node *list) {
  uint64_t total = 0;
  while (list->tag == K_CONS) {
    if (!enter_cube(k)) return &k->error;
    total++;
    list = head(k, list->b);
    k->depth--;
  }
  return list->tag == K_NIL ? number(k, total) : n;
}

static Node *maximum(K *k, Node *n, Node *x) {
  if (x->tag == K_INL) return n->b;
  Node *y = head(k, n->b);
  if (y->tag == K_INL || x == y) return x;
  if (x->tag != K_INR || y->tag != K_INR) return n;
  Node *a = head(k, x->a), *b = head(k, y->a);
  if (a->tag != K_CODE || b->tag != K_CODE) return n;
  return a->number < b->number ? y : x;
}

Node *embedding_step(K *k, Node *n) {
  if (n->tag == K_DECODE) return decode(k, n);
  Node *x = head(k, n->a);
  if (n->tag == K_COORDS && x->tag == K_ENCODED) return x->c;
  if (n->tag == K_BYTE_COUNT) return byte_count(k, n, x);
  if (n->tag == K_WORD_AT) return read_word(k, n, x);
  if (n->tag == K_SCORE) return score(k, n, x);
  if (n->tag == K_MAX) return maximum(k, n, x);
  return n;
}
