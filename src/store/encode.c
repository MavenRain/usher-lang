/* The byte format is specified in docs/STORAGE.md. */
#include "store/internal.h"
#include "store/hash.h"

static const char digits[] = "0123456789abcdef";

int is_digest(const char *text) {
  return text && strlen(text) == 64 && strspn(text, digits) == 64;
}

int same_bytes(Bytes a, Bytes b) {
  return a.size == b.size && (!a.size || !memcmp(a.data, b.data, a.size));
}

static void big(unsigned char *buf, uint64_t n, unsigned count) {
  while (count) {
    buf[--count] = (unsigned char)n;
    n >>= 8;
  }
}

static void frame(Digest *d, Bytes bytes) {
  unsigned char size[4];
  big(size, bytes.size, 4);
  digest_write(d, size, 4);
  digest_write(d, bytes.data, bytes.size);
}

void object_hash(const Object *v, char hex[65]) {
  Digest d;
  digest_init(&d);
  digest_write(&d, "usher.definition.v1", sizeof "usher.definition.v1" - 1);
  frame(&d, v->syntax);
  frame(&d, v->signature);
  frame(&d, v->core);
  digest_finish(&d, hex);
}

void detail_hash(const Diag *diag, char hex[65]) {
  const char *parts[] = {diag->code, diag->def, diag->msg};
  Digest d;
  digest_init(&d);
  digest_write(&d, "usher.detail.v1", sizeof "usher.detail.v1" - 1);
  for (unsigned i = 0; i < 3; i++) {
    Bytes b = {(unsigned char *)parts[i], (uint32_t)strlen(parts[i])};
    frame(&d, b);
  }
  digest_finish(&d, hex);
}

typedef struct {
  Store *s;
  Slot *slot;
  Machine *machine;
  Bytes bytes;
  unsigned cap;
  const char *binders[STORE_DEPTH];
  int scan, signature, previous;
} Writer;

static int append(Writer *w, const void *p, size_t n) {
  if (w->scan) return 1;
  if (n > STORE_FRAME - w->bytes.size)
    return fault(w->s, "STORE_LIMIT", "definition field exceeds 4 MiB");
  if (w->bytes.size + n > w->cap) {
    unsigned size = w->cap ? w->cap : 64;
    while (size < w->bytes.size + n) size *= 2;
    unsigned char *buf = reserve(w->s, size);
    if (!buf) return 0;
    if (w->bytes.size) memcpy(buf, w->bytes.data, w->bytes.size);
    w->bytes.data = buf;
    w->cap = size;
  }
  if (n) memcpy(w->bytes.data + w->bytes.size, p, n);
  w->bytes.size += (uint32_t)n;
  return 1;
}

static int byte(Writer *w, unsigned char b) {
  return append(w, &b, 1);
}

static int number(Writer *w, uint64_t n, unsigned count) {
  unsigned char buf[8];
  big(buf, n, count);
  return append(w, buf, count);
}

static int global(Writer *w, Slot *to) {
  unsigned char buf[32];
  if (w->scan) {
    if (to->supplied && to->supplied >= w->slot->supplied)
      return fault(w->s, "REFUSE_REC", "a definition can use only earlier declarations");
    return route(w->s, &w->slot->refs, to, 0);
  }
  const char *id = w->previous ? to->old.hash : to->version.hash;
  if (!is_digest(id)) return fault(w->s, "STORE_CORRUPT", "unresolved target digest");
  for (unsigned i = 0; i < 32; i++) {
    unsigned hi = (unsigned)(strchr(digits, id[2 * i]) - digits);
    unsigned lo = (unsigned)(strchr(digits, id[2 * i + 1]) - digits);
    buf[i] = (unsigned char)(16 * hi + lo);
  }
  if (!w->signature && !route(w->s, &w->slot->refs, to, to->used_by == w->slot)) return 0;
  return byte(w, 'g') && append(w, buf, sizeof buf);
}

static int syntax(Writer *w, const Term *t, unsigned level, unsigned depth) {
  if (!t) return byte(w, '-');
  if (depth >= STORE_DEPTH) return fault(w->s, "STORE_LIMIT", "syntax exceeds 256 levels");
  switch (t->kind) {
  case TERM_VAR: {
    for (unsigned i = level; i > 0; i--)
      if (w->binders[i - 1] && !strcmp(w->binders[i - 1], t->name))
        return byte(w, 'v') && number(w, level - i, 4);
    Slot *to = by_name(w->s, t->name);
    if (to) return global(w, to);
    size_t len = strlen(t->name);
    return byte(w, 'p') && number(w, len, 4) && append(w, t->name, len);
  }
  case TERM_NAT:
  case TERM_UNIV:
    return byte(w, t->kind == TERM_NAT ? 'n' : 'u') && number(w, t->nat, 8);
  case TERM_APP:
    return byte(w, 'a') && syntax(w, t->left, level, depth + 1) &&
           syntax(w, t->right, level, depth + 1);
  case TERM_LAM:
  case TERM_PI:
  case TERM_SIGMA:
    if (w->scan && t->name && (core_reserved(t->name) || cube_reserved(t->name)))
      return fault(w->s, "REFUSE_NAME", "a binder shadows a primitive");
    if (!byte(w, t->kind == TERM_LAM ? 'l' : t->kind == TERM_PI ? 'f' : 's') ||
        !syntax(w, t->left, level, depth + 1)) return 0;
    w->binders[level] = t->name;
    return syntax(w, t->right, level + 1, depth + 1);
  }
  return fault(w->s, "STORE_CORRUPT", "invalid syntax node");
}

int resolve_deps(Store *s, Slot *slot) {
  Writer w = {0};
  w.s = s;
  w.slot = slot;
  w.scan = 1;
  return syntax(&w, slot->decl.type, 0, 0) && syntax(&w, slot->decl.body, 0, 0);
}

/* A complete input file can repeat a previously checked caller. Compare
   the proposed syntax with the old targets substituted, including the
   slot of every occurrence. Equality of hashes alone would conflate
   distinct aliases. The remaining routes belong to the checked core. */
int same_source(Store *s, Slot *slot) {
  Ref *old = slot->prior.head;
  for (Ref *r = slot->refs.head; r; r = r->next) {
    if (!old || old->target != r->target || !r->target->old.hash[0]) return 0;
    old = old->next;
  }
  Writer w = {0};
  w.s = s;
  w.slot = slot;
  w.previous = w.signature = 1;
  if (!byte(&w, 'D') || !syntax(&w, slot->decl.type, 0, 0) ||
      !syntax(&w, slot->decl.body, 0, 0) || !same_bytes(w.bytes, slot->old.syntax)) return 0;
  slot->core_start = old;
  return 1;
}

static int core(Writer *w, const Core *t, unsigned depth) {
  if (!t) return byte(w, '-');
  if (depth >= STORE_DEPTH) return fault(w->s, "STORE_LIMIT", "core exceeds 256 levels");
  switch (t->kind) {
  case CORE_VAR:
    return byte(w, 'v') && number(w, t->index, 4);
  case CORE_GLOBAL: {
    Slot *to = t->index < w->machine->def_count ?
      by_name(w->s, w->machine->defs[t->index].name) : NULL;
    return to ? global(w, to) : fault(w->s, "STORE_CORRUPT", "invalid core reference");
  }
  case CORE_NAT:
  case CORE_UNIV:
    return byte(w, t->kind == CORE_NAT ? 'n' : 'u') && number(w, t->nat, 8);
  case CORE_APP:
  case CORE_LAM:
  case CORE_PI:
  case CORE_SIGMA:
    return byte(w, t->kind == CORE_APP ? 'a' : t->kind == CORE_LAM ? 'l' :
                t->kind == CORE_PI ? 'f' : 's') &&
           core(w, t->a, depth + 1) && core(w, t->b, depth + 1);
  case CORE_OP:
    if (!byte(w, 'o') || !number(w, t->op, 4) || !number(w, t->inst, 4) ||
        !number(w, t->field, 4) || !number(w, t->argc, 4)) return 0;
    for (uint32_t i = 0; i < t->argc; i++)
      if (!core(w, t->args[i], depth + 1)) return 0;
    return 1;
  case CORE_TRAP:
    break;
  }
  return fault(w->s, "STORE_CORRUPT", "invalid core node");
}

static Bytes take(Writer *w) {
  Bytes b = w->bytes;
  w->bytes.data = NULL;
  w->bytes.size = w->cap = 0;
  return b;
}

static int text(Writer *w, const char *str) {
  return append(w, str, strlen(str));
}

static int numeral(Writer *w, uint64_t n) {
  char buf[32];
  snprintf(buf, sizeof buf, "%llu", (unsigned long long)n);
  return text(w, buf);
}

/* A proof can refer to another proof. Keep the displayed type valid
   across renames by displaying those references as digests. */
static int proof_type(Writer *w, const Term *t, unsigned level) {
  switch (t->kind) {
  case TERM_VAR: {
    for (unsigned i = level; i; i--)
      if (w->binders[i - 1] && !strcmp(t->name, w->binders[i - 1]))
        return byte(w, 'x') && numeral(w, i - 1);
    Slot *to = by_name(w->s, t->name);
    return to ? byte(w, '#') && text(w, to->version.hash) : text(w, t->name);
  }
  case TERM_NAT: return numeral(w, t->nat);
  case TERM_UNIV: return text(w, "Type ") && numeral(w, t->nat);
  case TERM_APP:
    return byte(w, '(') && proof_type(w, t->left, level) && byte(w, ' ') &&
           proof_type(w, t->right, level) && byte(w, ')');
  case TERM_LAM:
  case TERM_PI:
  case TERM_SIGMA:
    if (!text(w, t->kind == TERM_LAM ? "(fun " : t->kind == TERM_SIGMA ? "(Sigma " : "(") ||
        !text(w, "(x") || !numeral(w, level)) return 0;
    if (t->left && (!text(w, " : ") || !proof_type(w, t->left, level))) return 0;
    w->binders[level] = t->name;
    return text(w, t->kind == TERM_LAM ? ") => " : t->kind == TERM_PI ? ") -> " : ") ") &&
           proof_type(w, t->right, level + 1) && byte(w, ')');
  }
  return 0;
}

int core_mentions(const Core *t, unsigned index) {
  if (!t) return 0;
  if (t->kind == CORE_VAR) return t->index == index;
  int binder = t->kind == CORE_LAM || t->kind == CORE_PI || t->kind == CORE_SIGMA;
  if (core_mentions(t->a, index) || core_mentions(t->b, index + binder)) return 1;
  for (uint32_t i = 0; i < t->argc; i++)
    if (core_mentions(t->args[i], index)) return 1;
  return 0;
}

/* Normalize display names on the fresh quotation only. Signature
   comparisons always use the binary encoding. */
static void display_names(Core *t) {
  if (!t) return;
  if (t->kind == CORE_PI && !core_mentions(t->b, 0)) t->name = NULL;
  else if (t->kind == CORE_PI || t->kind == CORE_LAM || t->kind == CORE_SIGMA) t->name = "x";
  display_names((Core *)t->a);
  display_names((Core *)t->b);
  for (uint32_t i = 0; i < t->argc; i++) display_names((Core *)t->args[i]);
}

static int display(Writer *w, const DefInfo *def) {
  Store *s = w->s;
  if (!def) {
    if (!text(w, "Proof ") || !proof_type(w, w->slot->decl.type->right, 0) || !byte(w, 0)) return 0;
    if (w->bytes.size > STORE_DISPLAY)
      return fault(s, "STORE_LIMIT", "proof type exceeds the display limit");
    w->slot->version.display = (const char *)w->bytes.data;
    return 1;
  }
  display_names((Core *)def->normal_type);
  /* The quoted type is closed. Unrelated globals must not affect the
     fresh names chosen for its binders. */
  Machine printer = *w->machine;
  printer.def_count = 0;
  printer.body_use = NULL;
  printer.fuel = EVAL_FUEL_STEPS;
  const Value *type = eval_core(&printer, NULL, def->normal_type);
  if (!type) return 0;
  if (!s->display_buf) s->display_buf = reserve(s, 65536);
  char *buf = s->display_buf;
  if (!buf) return 0;
  if (!value_print(&printer, NULL, 0, type, buf, 65536))
    return fault(s, "STORE_LIMIT", "type display exceeds the printer limit");
  w->slot->version.display = arena_strndup(s->arena, buf, strlen(buf));
  return w->slot->version.display || fault(s, "OOM", "no room for a type display");
}

int encode_checked(Store *s, Slot *slot, Machine *m) {
  Writer w = {0};
  Object *v = &slot->version;
  const DefInfo *def = slot->index == UINT32_MAX ? NULL : &m->defs[slot->index];
  w.s = s;
  w.slot = slot;
  w.machine = m;
  slot->refs.head = slot->refs.tail = NULL;
  if (!byte(&w, def ? 'D' : 'P') || !syntax(&w, slot->decl.type, 0, 0) ||
      !syntax(&w, slot->decl.body, 0, 0)) return 0;
  v->syntax = take(&w);
  w.signature = 1;
  if (!text(&w, "usher.type.v1") || !byte(&w, def ? 'D' : 'P') ||
      !(def ? core(&w, def->normal_type, 0) : syntax(&w, slot->decl.type, 0, 0))) return 0;
  v->signature = take(&w);
  w.signature = 0;
  if (def && (!core(&w, def->declared, 0) || !core(&w, def->body, 0))) return 0;
  v->core = take(&w);
  object_hash(v, v->hash);
  return display(&w, def);
}
