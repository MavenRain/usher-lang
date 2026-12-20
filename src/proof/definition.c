/* Stream the three v1 frames for admitted executable definitions.
   The store also builds display text and tracks database slots. Neither
   belongs on the execution path. Compute a second independent digest
   with 48-byte links, including the corresponding changes in lengths. */
#include "proof/program.h"
#include "proof/sponge.h"
#include "store/hash.h"
#include <stdlib.h>
#include <string.h>

typedef struct Binder Binder;
struct Binder {
  const char *name;
  const Binder *outer;
};

typedef struct {
  const Machine *machine;
  DefinitionKey *prior;
  uint32_t index;
  uint64_t bytes, wide;
  int counting;
  Digest sha;
  Sponge sha3;
} Encoding;

static void be(unsigned char *dest, uint64_t value, unsigned n) {
  while (n) {
    dest[--n] = (unsigned char)value;
    value >>= 8;
  }
}

static int write_pair(Encoding *e, const void *a, size_t n, const void *b, size_t m) {
  if (e->counting) {
    e->bytes += n;
    e->wide += m;
    return e->bytes <= UINT32_MAX && e->wide <= UINT32_MAX;
  }
  digest_write(&e->sha, a, n);
  absorb(&e->sha3, b, m);
  return 1;
}

static int raw(Encoding *e, const void *data, size_t n) {
  return write_pair(e, data, n, data, n);
}

static int number(Encoding *e, uint64_t value, unsigned size) {
  unsigned char buf[8];
  be(buf, value, size);
  return raw(e, buf, size);
}

static int tag(Encoding *e, char c) {
  return raw(e, &c, 1);
}

static int reference(Encoding *e, uint32_t i) {
  if (i >= e->index || e->machine->defs[i].origin != ORIGIN_PROGRAM) return 0;
  return tag(e, 'g') && write_pair(e, e->prior[i].v1, 32, e->prior[i].resolved, 48);
}

static int syntax(Encoding *e, const Term *t, const Binder *env) {
  if (!t) return tag(e, '-');
  switch (t->kind) {
    case TERM_VAR: {
      uint32_t skip = 0;
      for (const Binder *b = env; b; b = b->outer, skip++)
        if (b->name && !strcmp(b->name, t->name))
          return tag(e, 'v') && number(e, skip, 4);
      for (uint32_t i = 0; i < e->index; i++)
        if (!strcmp(t->name, e->machine->defs[i].name)) return reference(e, i);
      size_t len = strlen(t->name);
      return tag(e, 'p') && number(e, len, 4) && raw(e, t->name, len);
    }
    case TERM_NAT: case TERM_UNIV:
      return tag(e, t->kind == TERM_NAT ? 'n' : 'u') && number(e, t->nat, 8);
    case TERM_APP:
      return tag(e, 'a') && syntax(e, t->left, env) && syntax(e, t->right, env);
    case TERM_LAM: case TERM_PI: case TERM_SIGMA: {
      Binder b = {t->name, env};
      return tag(e, t->kind == TERM_LAM ? 'l' : t->kind == TERM_PI ? 'f' : 's') &&
             syntax(e, t->left, env) && syntax(e, t->right, &b);
    }
  }
  return 0;
}

static int core(Encoding *e, const Core *c) {
  if (!c) return tag(e, '-');
  switch (c->kind) {
    case CORE_VAR: return tag(e, 'v') && number(e, c->index, 4);
    case CORE_GLOBAL: return reference(e, c->index);
    case CORE_NAT: case CORE_UNIV:
      return tag(e, c->kind == CORE_NAT ? 'n' : 'u') && number(e, c->nat, 8);
    case CORE_APP: case CORE_PI: case CORE_LAM: case CORE_SIGMA:
      return tag(e, c->kind == CORE_APP ? 'a' : c->kind == CORE_LAM ? 'l' :
                    c->kind == CORE_PI ? 'f' : 's') &&
             core(e, c->a) && core(e, c->b);
    case CORE_OP:
      if (!tag(e, 'o') || !number(e, c->op, 4) || !number(e, c->inst, 4) ||
          !number(e, c->field, 4) || !number(e, c->argc, 4)) return 0;
      for (uint32_t i = 0; i < c->argc; i++) if (!core(e, c->args[i])) return 0;
      return 1;
    case CORE_TRAP: return 0;
  }
  return 0;
}

static int content(Encoding *e, const Decl *d, unsigned field) {
  const DefInfo *f = &e->machine->defs[e->index];
  if (!field) return tag(e, 'D') && syntax(e, d->type, NULL) && syntax(e, d->body, NULL);
  if (field == 1)
    return raw(e, "usher.type.v1D", sizeof "usher.type.v1D" - 1) && core(e, f->normal_type);
  return core(e, f->declared) && core(e, f->body);
}

static int encode(Encoding *e, const Decl *d) {
  DefinitionKey *k = e->prior + e->index;
  char hex[65];
  digest_init(&e->sha);
  digest_write(&e->sha, "usher.definition.v1", sizeof "usher.definition.v1" - 1);
  hash_start(&e->sha3);
  absorb(&e->sha3, "usher.resolved.v1", sizeof "usher.resolved.v1" - 1);
  for (unsigned field = 0; field < 3; field++) {
    unsigned char a[4], b[4];
    e->bytes = e->wide = 0;
    e->counting = 1;
    if (!content(e, d, field)) return 0;
    be(a, e->bytes, 4);
    be(b, e->wide, 4);
    e->counting = 0;
    write_pair(e, a, 4, b, 4);
    if (!content(e, d, field)) return 0;
  }
  digest_finish(&e->sha, hex);
  for (unsigned i = 0; i < 8; i++) be(k->v1 + 4*i, e->sha.words[i], 4);
  hash_finish(&e->sha3, k->resolved);
  return 1;
}

int definition_keys(const DeclList *list, const Machine *m, const IrProgram *ir,
                    DefinitionKey *keys) {
  Encoding e = {0};
  e.machine = m;
  e.prior = calloc((size_t)m->def_count + 1, sizeof *e.prior);
  if (!e.prior) return 0;
  size_t next = 0, matches = 0;
  for (uint32_t i = 0; i < m->def_count; i++) {
    if (m->defs[i].origin != ORIGIN_PROGRAM) continue;
    const char *name = m->defs[i].name;
    while (next < list->count && strcmp(list->items[next].name, name)) next++;
    e.index = i;
    if (next == list->count || !encode(&e, list->items + next++)) {
      free(e.prior);
      return 0;
    }
    if (m->defs[i].entry)
      for (size_t j = 0; j < ir->func_count; j++)
        if (!strcmp(name, ir->funcs[j].name)) {
          keys[j] = e.prior[i];
          matches++;
          break;
        }
  }
  free(e.prior);
  return matches == ir->func_count;
}
