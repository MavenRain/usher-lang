/* Closed driver for a single simulated insertion. Only the fixed driver
   can touch memory, call the two readers or access the private book.
   All decisions are checked scalar functions. See docs/RUN.md. */
#include <string.h>
#include "run-link.h"
#include "wasm.h"

/* Type indices and function indices coincide. The final letter is
   the result. Nat and Flag both use i64 but have different contracts. */
static const struct { const char *name, *shape; } abi[FUNCTIONS] = {
  {"current", "N"}, {"events", "NN"}, {"run", "NNNNNN"}, {NULL, "NNNNF"},
  {"simRange", "NNNNNF"}, {"simAscii", "NF"},
  {"simCurrent", "NNNNNFN"}, {"simSelect", "NNNNNNNN"},
  {"simPoint", "NNNNNFN"}, {"simGate", "NNNNNNNNNNFFF"},
  {"simDecide", "NNFFN"}, {"simSpent", "NF"}, {"simWrote", "NF"},
  {"simCaller", "NN"}
};

static const IrFunc *resolve(const IrProgram *p, const char *name, const char *shape) {
  for (size_t i = 0; i < p->func_count; i++) {
    const IrFunc *f = &p->funcs[i];
    if (strcmp(name, f->name)) continue;
    if (f->param_count + 1 != strlen(shape)) return NULL;
    for (size_t j = 0; j <= f->param_count; j++) {
      IrScalar scalar = j == f->param_count ? f->result : f->params[j];
      if (scalar != (shape[j] == 'F' ? IR_SCALAR_FLAG : IR_SCALAR_NAT)) return NULL;
    }
    return f;
  }
  return NULL;
}

static int types(Sink *s, const void *arg) {
  (void)arg;
  if (!put_uleb(s, FUNCTIONS)) return 0;
  for (unsigned i = 0; i < FUNCTIONS; i++) {
    size_t n = strlen(abi[i].shape) - 1;
    if (!op2(s, TYPE_FUNC, n)) return 0;
    for (size_t j = 0; j < n; j++) if (!put_byte(s, TYPE_I64)) return 0;
    if (!put_uleb(s, 1) || !put_byte(s, TYPE_I64)) return 0;
  }
  return 1;
}

static int imports(Sink *s, const void *arg) {
  (void)arg;
  if (!put_uleb(s, RUN)) return 0;
  for (unsigned i = 0; i < RUN; i++)
    if (!put_name(s, "sim") || !put_name(s, abi[i].name) || !op2(s, 0, i)) return 0;
  return 1;
}

static int functions(Sink *s, const void *arg) {
  (void)arg;
  if (!put_uleb(s, FUNCTIONS - RUN)) return 0;
  for (unsigned i = RUN; i < FUNCTIONS; i++) if (!put_uleb(s, i)) return 0;
  return 1;
}

static int memory(Sink *s, const void *arg) {
  (void)arg;
  /* One unshared memory with minimum and maximum one page. */
  return put_uleb(s, 1) && put_byte(s, 1) && put_uleb(s, 1) && put_uleb(s, 1);
}

enum { ENTERED, BOOK, GLOBALS };

static int globals(Sink *s, const void *arg) {
  (void)arg;
  if (!put_uleb(s, GLOBALS)) return 0;
  for (unsigned i = 0; i < GLOBALS; i++)
    if (!put_byte(s, TYPE_I64) || !put_byte(s, 1) ||
        !i64_const(s, 0) || !put_byte(s, OP_END)) return 0;
  return 1;
}

static int exports(Sink *s, const void *arg) {
  (void)arg;
  return put_uleb(s, 2) && put_name(s, abi[RUN].name) && op2(s, 0, RUN) &&
         put_name(s, "memory") && op2(s, 2, 0);
}

enum {
  TARGET, RUN_PIN, PROMPT_PIN, OFFSET, LENGTH,
  ANSWER, SEEN, INITIAL, NONCE, REQUEST, CUT, OPEN, DEBIT, WRITE,
  GOOD, STATUS, EVENT, TEXT, MAX_BYTES = 32, LOCALS = TEXT + MAX_BYTES
};

static int get(Sink *s, unsigned x) { return op2(s, OP_LOCAL_GET, x); }
static int set(Sink *s, unsigned x) { return op2(s, OP_LOCAL_SET, x); }
static int call(Sink *s, unsigned f) { return op2(s, OP_CALL, f); }
static int then(Sink *s) { return put_byte(s, OP_IF) && put_byte(s, TYPE_EMPTY); }
static int when_zero(Sink *s) { return put_byte(s, OP_I64_EQZ) && then(s); }
/* Only checked Flags reach this conversion. */
static int when_true(Sink *s) { return put_byte(s, OP_I32_WRAP_I64) && then(s); }
static int end(Sink *s) { return put_byte(s, OP_END); }

static int assign(Sink *s, unsigned x, unsigned value) {
  return i64_const(s, value) && set(s, x);
}

/* The driver calls this only with fixed field boundaries. */
static int field(Sink *s, unsigned word, unsigned shift, unsigned mask) {
  return get(s, word) && i64_const(s, shift) && put_byte(s, OP_I64_SHR_U) &&
         i64_const(s, mask) && put_byte(s, OP_I64_AND);
}

static int identity(Sink *s, unsigned word) {
  return field(s, word, 0, 0xffffff) && field(s, word, 24, 255) && field(s, word, 32, 255);
}

static int route(Sink *s, unsigned word) {
  return field(s, word, 56, 3) && field(s, word, 58, 1);
}

static int pins(Sink *s) {
  return get(s, TARGET) && get(s, RUN_PIN) && get(s, PROMPT_PIN);
}

/* Move the whole input to locals before crossing the import boundary.
   Only executed for length <= 32 and offset <= 65536 - length. */
static int freeze(Sink *s) {
  int ok = assign(s, GOOD, 1);
  for (unsigned i = 0; i < MAX_BYTES && ok; i++) {
    ok = get(s, LENGTH) && i64_const(s, i) && put_byte(s, OP_I64_GT_U) && then(s) &&
           get(s, OFFSET) && put_byte(s, OP_I32_WRAP_I64) &&
           op2(s, OP_I64_LOAD8_U, 0) && put_uleb(s, i) && set(s, TEXT + i) &&
           get(s, GOOD) && get(s, TEXT + i) && call(s, ASCII) &&
           put_byte(s, OP_I64_AND) && set(s, GOOD) && end(s);
  }
  return ok;
}

/* The point and the issue are immutable locals. There is no call
   out of the module between reading the book and publishing the log. */
static int dispatch(Sink *s) {
  return assign(s, REQUEST, 32) &&
         get(s, INITIAL) && call(s, EVENTS) && set(s, CUT) &&
         get(s, CUT) && identity(s, CUT) && route(s, CUT) && call(s, POINT) && set(s, STATUS) &&
         get(s, STATUS) && pins(s) && field(s, INITIAL, 40, 65535) &&
         identity(s, CUT) && field(s, CUT, 40, 65535) && route(s, CUT) &&
         field(s, CUT, 59, 1) && op2(s, OP_GLOBAL_GET, BOOK) && put_byte(s, OP_I64_OR) &&
         call(s, GATE) && set(s, OPEN) &&
         get(s, STATUS) && field(s, CUT, 61, 3) && field(s, CUT, 60, 1) && get(s, OPEN) &&
         call(s, DECIDE) && set(s, EVENT) &&
         get(s, EVENT) && call(s, SPENT) && set(s, DEBIT) &&
         get(s, DEBIT) && op2(s, OP_GLOBAL_SET, BOOK) &&
         get(s, EVENT) && call(s, WROTE) && set(s, WRITE) &&
         get(s, EVENT) && call(s, CALLER) && set(s, ANSWER);
}

static int observe(Sink *s) {
  return assign(s, SEEN, 1) && call(s, CURRENT) && set(s, INITIAL) &&
         get(s, INITIAL) && identity(s, INITIAL) && route(s, INITIAL) &&
         call(s, OBSERVE) && set(s, STATUS) &&
         get(s, STATUS) && when_zero(s) && assign(s, NONCE, 16) && end(s) &&
         get(s, STATUS) && pins(s) && identity(s, INITIAL) && call(s, CHOOSE) && set(s, ANSWER) &&
         get(s, ANSWER) && when_zero(s) && dispatch(s) && end(s);
}

/* Guard each native memory operation independently of the checked
   range predicate. The subtraction runs only with a length up to 32. */
static int prepare(Sink *s) {
  return assign(s, ANSWER, 6) &&
         get(s, LENGTH) && i64_const(s, MAX_BYTES) && put_byte(s, OP_I64_LE_U) && then(s) &&
         get(s, OFFSET) && i64_const(s, 65536) && get(s, LENGTH) && put_byte(s, OP_I64_SUB) &&
         put_byte(s, OP_I64_LE_U) && then(s) &&
         pins(s) && get(s, OFFSET) && get(s, LENGTH) && call(s, RANGE) && when_true(s) &&
         freeze(s) && get(s, GOOD) && when_true(s) &&
         pins(s) && get(s, LENGTH) && call(s, POLICY) && when_zero(s) &&
         assign(s, ANSWER, 2) && put_byte(s, OP_ELSE) && observe(s) &&
         end(s) && end(s) && end(s) && end(s) && end(s);
}

/* A header word stores its local as is. A payload word or byte
   stores zero unless WRITE is set. */
typedef enum { STORE_HEADER_WORD, STORE_PAYLOAD_WORD, STORE_PAYLOAD_BYTE } StoreKind;

/* Commit a single private record. The caller receives only ANSWER.
   Clear every unused byte even if an import changed the page. */
static int store(Sink *s, unsigned local, unsigned offset, StoreKind kind) {
  int byte = kind == STORE_PAYLOAD_BYTE;
  if (!op2(s, OP_I32_CONST, 0)) return 0;
  if (kind == STORE_HEADER_WORD) {
    if (!get(s, local)) return 0;
  } else if (!i64_const(s, 0) || !get(s, local) || !get(s, WRITE) ||
             !put_byte(s, OP_I64_EQZ) || !put_byte(s, OP_SELECT)) return 0;
  return op2(s, byte ? OP_I64_STORE8 : OP_I64_STORE, byte ? 0 : 3) && put_uleb(s, offset);
}

static int commit_record(Sink *s) {
  static const unsigned header[] = {ANSWER, SEEN, INITIAL, NONCE, REQUEST, CUT, OPEN, DEBIT, WRITE};
  for (unsigned i = 0; i < sizeof header / sizeof header[0]; i++)
    if (!store(s, header[i], 8 * i, STORE_HEADER_WORD)) return 0;
  if (!store(s, TARGET, 72, STORE_PAYLOAD_WORD) || !store(s, LENGTH, 80, STORE_PAYLOAD_WORD))
    return 0;
  for (unsigned i = 0; i < MAX_BYTES; i++)
    if (!store(s, TEXT + i, 88 + i, STORE_PAYLOAD_BYTE)) return 0;
  return 1;
}

static int driver(Sink *s, const void *arg) {
  (void)arg;
  return put_uleb(s, 1) && put_uleb(s, LOCALS - ANSWER) && put_byte(s, TYPE_I64) &&
         op2(s, OP_GLOBAL_GET, ENTERED) && when_zero(s) &&
         i64_const(s, 1) && op2(s, OP_GLOBAL_SET, ENTERED) &&
         put_byte(s, OP_ELSE) && i64_const(s, 6) && put_byte(s, OP_RETURN) && end(s) &&
         prepare(s) && commit_record(s) && get(s, ANSWER) && end(s);
}

static int code(Sink *s, const void *arg) {
  const RunLink *link = arg;
  if (!put_uleb(s, FUNCTIONS - RUN) || !sized(s, driver, NULL)) return 0;
  for (unsigned i = POLICY; i < FUNCTIONS; i++)
    if (!sized(s, part_entry, link->fn[i])) return 0;
  return 1;
}

int link_run(const IrProgram *user, const char *entry, const IrProgram *provider,
             RunLink *link, Diag *diag) {
  if (!ir_valid(user) || !ir_valid(provider))
    return diag_fail(diag, "SAFETY_LOWER", NULL, "invalid scalar program");
  link->fn[POLICY] = resolve(user, entry, abi[POLICY].shape);
  if (!link->fn[POLICY])
    return diag_fail(diag, "RUN_POLICY", entry, "expected Nat -> Nat -> Nat -> Nat -> Flag");
  for (unsigned i = RANGE; i < FUNCTIONS; i++) {
    link->fn[i] = resolve(provider, abi[i].name, abi[i].shape);
    if (!link->fn[i]) return diag_fail(diag, "RUN_ABI", abi[i].name, "invalid provider signature");
  }
  return 1;
}

int write_run(const IrProgram *user, const char *entry, const IrProgram *provider,
              FILE *module, Diag *diag) {
  Sink s = {module, 0, stderr};
  RunLink link = {{NULL}};
  if (!link_run(user, entry, provider, &link, diag)) return 0;
  if (wasm_header(&s) && section(&s, SECTION_TYPE, types, NULL) &&
      section(&s, SECTION_IMPORT, imports, NULL) && section(&s, SECTION_FUNCTION, functions, NULL) &&
      section(&s, SECTION_MEMORY, memory, NULL) && section(&s, SECTION_GLOBAL, globals, NULL) &&
      section(&s, SECTION_EXPORT, exports, NULL) && section(&s, SECTION_CODE, code, &link)) return 1;
  return diag_fail(diag, ferror(module) ? "IO" : "SAFETY_LOWER", NULL, "cannot emit run");
}
