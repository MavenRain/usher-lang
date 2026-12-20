/* Private Wasmtime transport. A constructor transfers each child
   into its parent. Wasmtime owns callback results. The test owns
   and deletes each top-level argument and returned report. */
#include <string.h>
#include "values.h"

static const char *const failures[] = {
  "gone", "denied", "unsupported", "hidden", "unbound", "changed", "timeout"
};
static const char *const routes[] = {"none", "other", "single", "broadcast"};
static const char *const modes[] = {"no-primitive", "acknowledged", "lost-before", "lost-after"};
static const char *const parts[] = {"first", "second", "third", "fourth"};
static const char *const ids[] = {"provider", "endpoint", "incarnation", "run-id", "prompt-id"};

static Val record(size_t size) {
  Val v = {.kind = WASMTIME_COMPONENT_RECORD};
  wasmtime_component_valrecord_new_uninit(&v.of.record, size);
  return v;
}

static void set(Val *record, size_t i, const char *name, Val value) {
  wasmtime_component_valrecord_entry_t *e = &record->of.record.data[i];
  wasm_name_new_from_string(&e->name, name);
  e->val = value;
}

static Val word(Word n) {
  Val v = {.kind = WASMTIME_COMPONENT_U64};
  v.of.u64 = n;
  return v;
}

static Val pin(Word n, int present) {
  Val v = {.kind = WASMTIME_COMPONENT_OPTION}, id = word(n);
  v.of.option = present ? wasmtime_component_val_new(&id) : NULL;
  return v;
}

void arguments(Val args[2], const Input *in, const Edge *edge) {
  Word a[] = {in->target & 255, (in->target >> 8) & 255, in->target >> 16, in->run, in->prompt};
  if (edge && edge->field <= PROMPT_PIN) {
    /* The typed edge starts from draft.txt, even when its control
       uses the packed invalid-target sentinel. */
    a[0] = 1; a[1] = 2; a[2] = 3;
    a[edge->field] = edge->value;
  }
  args[0] = record(5);
  for (unsigned i = 0; i < 3; i++) set(args, i, ids[i], word(a[i]));
  set(args, 3, ids[3], pin(a[3], a[3] || (edge && edge->field == RUN_PIN)));
  set(args, 4, ids[4], pin(a[4], a[4] || (edge && edge->field == PROMPT_PIN)));
  Val bytes = record(4);
  for (unsigned i = 0; i < 4; i++) set(&bytes, i, parts[i], word(in->bytes[i]));
  args[1] = record(3);
  set(args + 1, 0, "offset", word(edge && edge->field == OFFSET ? edge->value : in->offset));
  set(args + 1, 1, "length", word(in->length));
  set(args + 1, 2, "bytes", bytes);
}

static Val symbol(const char *name) {
  Val v = {.kind = WASMTIME_COMPONENT_ENUM};
  wasm_name_new_from_string(&v.of.enumeration, name);
  return v;
}

static Val flag(Word n) {
  Val v = {.kind = WASMTIME_COMPONENT_BOOL};
  v.of.boolean = (n & 1) != 0;
  return v;
}

static Val observation(Word w) {
  Val v = record(11);
  for (unsigned i = 0; i < 5; i++) {
    Val byte = {.kind = WASMTIME_COMPONENT_U8};
    byte.of.u8 = (uint8_t)(w >> (8 * i));
    set(&v, i, ids[i], byte);
  }
  Val epoch = {.kind = WASMTIME_COMPONENT_U16};
  epoch.of.u16 = (uint16_t)(w >> 40);
  set(&v, 5, "epoch", epoch);
  set(&v, 6, "routing", symbol(routes[(w >> 56) & 3]));
  set(&v, 7, "live", flag(w >> 58));
  set(&v, 8, "spent", flag(w >> 59));
  set(&v, 9, "detached", flag(w >> 60));
  set(&v, 10, "mode", symbol(modes[(w >> 61) & 3]));
  return v;
}

Val reply(Word raw, int malformed) {
  const Word tag = UINT64_C(1) << 63;
  Val v = {.kind = WASMTIME_COMPONENT_VARIANT}, value;
  const char *arm;
  if (!malformed && raw < tag) {
    arm = "observed";
    value = observation(raw);
  } else if (!malformed && raw > tag && raw <= tag + 7) {
    arm = "failed";
    value = symbol(failures[raw - tag - 1]);
  } else {
    arm = "malformed";
    value = word(raw);
  }
  wasm_name_new_from_string(&v.of.variant.discriminant, arm);
  v.of.variant.val = wasmtime_component_val_new(&value);
  return v;
}

static int named(const wasm_name_t *name, const char *s) {
  return name->size == strlen(s) && !memcmp(name->data, s, name->size);
}

static const Val *get(const Val *r, size_t i, const char *name, wasmtime_component_valkind_t kind) {
  if (!r || r->kind != WASMTIME_COMPONENT_RECORD || i >= r->of.record.size) return NULL;
  const wasmtime_component_valrecord_entry_t *e = &r->of.record.data[i];
  return e->val.kind == kind && named(&e->name, name) ? &e->val : NULL;
}

static int ordinal(const Val *v, const char *const *names, unsigned count) {
  if (v && v->kind == WASMTIME_COMPONENT_ENUM)
    for (unsigned i = 0; i < count; i++)
      if (named(&v->of.enumeration, names[i])) return (int)i;
  return -1;
}

int initial_word(const Val *v, Word *out) {
  Word w = 0;
  for (unsigned i = 0; i < 5; i++) {
    const Val *byte = get(v, i, ids[i], WASMTIME_COMPONENT_U8);
    if (!byte) return 0;
    w |= (Word)byte->of.u8 << (8 * i);
  }
  const Val *epoch = get(v, 5, "epoch", WASMTIME_COMPONENT_U16);
  int route = ordinal(get(v, 6, "routing", WASMTIME_COMPONENT_ENUM), routes, 4);
  const Val *live = get(v, 7, "live", WASMTIME_COMPONENT_BOOL);
  const Val *spent = get(v, 8, "spent", WASMTIME_COMPONENT_BOOL);
  const Val *detached = get(v, 9, "detached", WASMTIME_COMPONENT_BOOL);
  int mode = ordinal(get(v, 10, "mode", WASMTIME_COMPONENT_ENUM), modes, 4);
  if (!epoch || route < 0 || !live || !spent || !detached || mode < 0 || v->of.record.size != 11)
    return 0;
  *out = w | ((Word)epoch->of.u16 << 40) | ((Word)route << 56) |
         ((Word)live->of.boolean << 58) | ((Word)spent->of.boolean << 59) |
         ((Word)detached->of.boolean << 60) | ((Word)mode << 61);
  return 1;
}

static Word outcome(const Val *v) {
  const wasm_name_t *arm = &v->of.variant.discriminant;
  const Val *payload = v->of.variant.val;
  if (named(arm, "refused")) return (Word)(1 + ordinal(payload, failures, 7));
  if (!payload && named(arm, "queued")) return 8;
  if (!payload && named(arm, "uncertain")) return 9;
  return 0;
}

int unpack(const Val *v, Report *out) {
  const Val *status = get(v, 0, "status", WASMTIME_COMPONENT_VARIANT);
  const Val *audit = get(v, 1, "audit", WASMTIME_COMPONENT_OPTION);
  if (!status || !audit || v->of.record.size != 2) return 0;
  out->words[0] = outcome(status);
  if (!out->words[0]) return 0;
  const Val *journal = audit->of.option;
  out->audit = journal != NULL;
  if (!journal) return 1;
  static const char *const names[] = {
    "called", "raw-current", "use-id", "request-id", "raw-events",
    "gate", "debit", "inserted", "target", "length"
  };
  for (unsigned i = 0; i < 10; i++) {
    int bit = i == 0 || (i >= 5 && i <= 7);
    const Val *field = get(journal, i, names[i], bit ? WASMTIME_COMPONENT_BOOL : WASMTIME_COMPONENT_U64);
    if (!field) return 0;
    out->words[1 + i] = bit ? (Word)field->of.boolean : field->of.u64;
  }
  const Val *bytes = get(journal, 10, "payload", WASMTIME_COMPONENT_RECORD);
  if (!bytes || bytes->of.record.size != 4 || journal->of.record.size != 11) return 0;
  for (unsigned i = 0; i < 4; i++) {
    const Val *field = get(bytes, i, parts[i], WASMTIME_COMPONENT_U64);
    if (!field) return 0;
    out->words[11 + i] = field->of.u64;
  }
  return 1;
}
