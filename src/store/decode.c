#include "store/internal.h"

/* Decode names only at the boundary to the checker. Fresh names cannot
   collide with a user name or with one of the checker's eta binders. */
typedef struct {
  Store *s;
  Bytes input;
  Ref *next;
  const char *binders[STORE_DEPTH];
} Reader;

static int damaged(Reader *r) {
  return fault(r->s, "STORE_CORRUPT", "invalid checked tree or reference");
}

static const unsigned char *read_bytes(Reader *r, size_t n) {
  if (n > r->input.size) {
    damaged(r);
    return NULL;
  }
  const unsigned char *p = r->input.data;
  r->input.data += n;
  r->input.size -= (uint32_t)n;
  return p;
}

static uint64_t read_number(Reader *r, unsigned len) {
  const unsigned char *p = read_bytes(r, len);
  uint64_t n = 0;
  if (p) for (unsigned i = 0; i < len; i++) n = (n << 8) | p[i];
  return n;
}

static Slot *read_global(Reader *r) {
  const unsigned char *raw = read_bytes(r, 32);
  char id[65];
  static const char digits[] = "0123456789abcdef";
  if (!raw) return NULL;
  for (unsigned i = 0; i < 32; i++) {
    id[2 * i] = digits[raw[i] >> 4];
    id[2 * i + 1] = digits[raw[i] & 15];
  }
  id[64] = 0;
  if (r->s->historical) return by_hash(r->s, id);
  if (!r->next || strcmp(r->next->target->old.hash, id)) {
    damaged(r);
    return NULL;
  }
  Slot *target = r->next->target;
  r->next = r->next->next;
  return target;
}

static const char *fresh(Reader *r, unsigned level) {
  char *name = reserve(r->s, 16);
  if (name) snprintf(name, 16, "%%b%u", level);
  return name;
}

static int term(Reader *r, const Term **out, unsigned level, unsigned depth, int optional) {
  if (r->s->diag->set) return 0;
  unsigned tag = (unsigned)read_number(r, 1);
  if (optional && tag == '-') {
    *out = NULL;
    return 1;
  }
  if (depth >= STORE_DEPTH) return damaged(r);
  Term *t = reserve(r->s, sizeof *t);
  if (!t) return 0;
  *out = t;
  switch (tag) {
  case 'v': {
    uint32_t i = (uint32_t)read_number(r, 4);
    if (i >= level) return damaged(r);
    t->kind = TERM_VAR;
    t->name = r->binders[level - i - 1];
    break;
  }
  case 'g': {
    Slot *target = read_global(r);
    if (!target) return 0;
    t->kind = TERM_VAR;
    t->name = target->name;
    break;
  }
  case 'p': {
    uint32_t len = (uint32_t)read_number(r, 4);
    const unsigned char *raw = read_bytes(r, len);
    if (!raw || !len || len >= STORE_LABEL || memchr(raw, 0, len)) return damaged(r);
    t->kind = TERM_VAR;
    t->name = arena_strndup(r->s->arena, (const char *)raw, len);
    if (!t->name) return fault(r->s, "OOM", "no room for a primitive");
    if (!(core_builtin(t->name) || cube_reserved(t->name)) || by_name(r->s, t->name))
      return damaged(r);
    break;
  }
  case 'n':
  case 'u':
    t->kind = tag == 'n' ? TERM_NAT : TERM_UNIV;
    t->nat = read_number(r, 8);
    if (tag == 'u' && t->nat > 2) return damaged(r);
    break;
  case 'a':
    t->kind = TERM_APP;
    return term(r, &t->left, level, depth + 1, 0) && term(r, &t->right, level, depth + 1, 0);
  case 'l':
  case 'f':
  case 's':
    t->kind = tag == 'l' ? TERM_LAM : tag == 'f' ? TERM_PI : TERM_SIGMA;
    if (!term(r, &t->left, level, depth + 1, tag == 'l')) return 0;
    t->name = r->binders[level] = fresh(r, level);
    return t->name && term(r, &t->right, level + 1, depth + 1, 0);
  default: return damaged(r);
  }
  return !r->s->diag->set;
}

int decode_syntax(Store *s, Slot *slot) {
  Reader r = {0};
  r.s = s;
  r.input = slot->old.syntax;
  r.next = slot->prior.head;
  Decl *d = &slot->decl;
  d->name = slot->name;
  d->origin = ORIGIN_PROGRAM;
  d->kind = DECL_DEF;
  unsigned tag = (unsigned)read_number(&r, 1);
  if ((tag != 'P' && tag != 'D') || !term(&r, &d->type, 0, 0, tag == 'D') ||
      !term(&r, &d->body, 0, 0, 0) || r.input.size || (tag == 'P') != cube_marker(d->type) ||
      (tag == 'P' && (slot->old.core.size || r.next)))
    return damaged(&r);
  slot->core_start = r.next;
  return 1;
}

static int arity(Op op) {
  switch (op) {
  case OP_NAT: case OP_FLAG: case OP_UNIT: case OP_UNIT_VAL:
  case OP_FLAG_YES: case OP_FLAG_NO: case OP_NONE: case OP_NIL: case OP_REFL:
    return 0;
  case OP_OPTION: case OP_LIST: case OP_INL: case OP_INR: case OP_SOME:
  case OP_FIRST: case OP_SECOND: case OP_PURE: case OP_WITNESS:
  case OP_PAYLOAD: case OP_SYMM: case OP_FIN: case OP_INDEX:
    return 1;
  case OP_PROD: case OP_SUM: case OP_PAIR: case OP_CONS: case OP_PACK:
  case OP_MAP: case OP_BIND: case OP_FILTER: case OP_TRANS: case OP_CONG:
  case OP_NAT_ADD: case OP_NAT_SUB: case OP_NAT_MUL: case OP_NAT_DIV:
  case OP_CHECK_ADD: case OP_CHECK_MUL: case OP_CHECK_DIV: case OP_CHECK_FIN:
  case OP_FIN_VAL: case OP_NAT_EQ: case OP_NAT_LE:
    return 2;
  case OP_EQ: case OP_EITHER: case OP_OPTION_ELIM: case OP_FOLD_NAT:
  case OP_FOLD_LIST: case OP_UNFOLD: case OP_TRANSPORT: case OP_FLAG_IF:
    return 3;
  case OP_FAMILY: case OP_CTOR: case OP_FOLD_FAMILY: case OP_PROJ:
    return -1;
  }
  return -1;
}

static int read_core(Reader *r, const Core **out, unsigned level, unsigned depth, int optional) {
  if (r->s->diag->set) return 0;
  unsigned tag = (unsigned)read_number(r, 1);
  if (optional && tag == '-') {
    *out = NULL;
    return 1;
  }
  if (depth >= STORE_DEPTH) return damaged(r);
  Core *t = reserve(r->s, sizeof *t);
  if (!t) return 0;
  *out = t;
  switch (tag) {
  case 'v':
    t->kind = CORE_VAR;
    t->index = (uint32_t)read_number(r, 4);
    if (t->index >= level) return damaged(r);
    break;
  case 'g': {
    Slot *to = read_global(r);
    if (!to || to->index == UINT32_MAX) return damaged(r);
    t->kind = CORE_GLOBAL;
    t->index = to->index;
    break;
  }
  case 'n':
  case 'u':
    t->kind = tag == 'n' ? CORE_NAT : CORE_UNIV;
    t->nat = read_number(r, 8);
    if (tag == 'u' && t->nat >= UNIVERSE_MAX) return damaged(r);
    break;
  case 'a':
    t->kind = CORE_APP;
    return read_core(r, &t->a, level, depth + 1, 0) &&
           read_core(r, &t->b, level, depth + 1, 0);
  case 'l':
  case 'f':
  case 's':
    t->kind = tag == 'l' ? CORE_LAM : tag == 'f' ? CORE_PI : CORE_SIGMA;
    if (!read_core(r, &t->a, level, depth + 1, tag == 'l') ||
        !read_core(r, &t->b, level + 1, depth + 1, 0)) return 0;
    t->name = (t->kind == CORE_PI && !core_mentions(t->b, 0)) ? NULL : "x";
    return 1;
  case 'o': {
    uint32_t op = (uint32_t)read_number(r, 4);
    if (op > OP_PROJ) return damaged(r);
    t->kind = CORE_OP;
    t->op = (Op)op;
    t->inst = (uint32_t)read_number(r, 4);
    t->field = (uint32_t)read_number(r, 4);
    t->argc = (uint32_t)read_number(r, 4);
    uint32_t max_inst = op == OP_FILTER ? CARRIER_LIST :
      (op == OP_PURE || op == OP_MAP || op == OP_BIND) ? CARRIER_SUM : 0;
    if (t->field || t->inst > max_inst ||
        t->argc > 3 || arity(t->op) != (int)t->argc) return damaged(r);
    if (t->argc) {
      const Core **args = reserve(r->s, t->argc * sizeof *args);
      if (!args) return 0;
      t->args = args;
      for (unsigned i = 0; i < t->argc; i++)
        if (!read_core(r, &args[i], level, depth + 1, 0)) return 0;
    }
    break;
  }
  default: return damaged(r);
  }
  return !r->s->diag->set;
}

/* Only compiler-produced objects with a verified digest and unchanged
   input signatures are eligible for this path. Rebind by slot, never
   by the position a definition had in the earlier compiler invocation. */
int restore_core(Store *s, Slot *slot, Machine *m) {
  Reader r = {0};
  r.s = s;
  r.input = slot->old.core;
  r.next = slot->core_start;
  if (m->def_count >= m->def_cap) return damaged(&r);
  DefInfo *d = &m->defs[m->def_count];
  d->name = m->def = slot->name;
  d->origin = ORIGIN_PROGRAM;
  if (!read_core(&r, &d->declared, 0, 0, 0) || !read_core(&r, &d->body, 0, 0, 0) ||
      r.next || r.input.size) return damaged(&r);
  d->type = eval_core(m, NULL, d->declared);
  if (!d->type) return 0;
  slot->index = m->def_count++;
  return 1;
}
