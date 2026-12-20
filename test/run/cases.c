/* Test oracle for a one-draft instance. Interpret the checked residuals.
   Use shifts in the test packer and division in the test decoder. */
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "front/check.h"
#include "front/front.h"
#include "front/lower.h"
#include "c11.h"
#include "run.h"
#include "../component/edges.h"

typedef uint64_t Word;
enum { PANEL = 197121, REPLACEMENT = 262657, MAX_TEXT = 32 };
static const Word failure = UINT64_C(1) << 63;
static const char draft[] = "Keep it as a regression test.";

typedef struct {
  Word t, r, p, off, len, first, last;
  unsigned char text[MAX_TEXT];
} Case;

typedef struct {
  Machine provider, policy;
  FILE *inputs, *answers;
  const char *entry;
  unsigned cases;
  int failed;
} Suite;

static int load(Arena *a, Diag *d, Machine *m, const char *file, IrProgram *ir) {
  char *source;
  size_t n;
  DeclList list;
  return read_source(a, file, &source, &n, d) &&
         front_load(a, file, source, n, &list, d) &&
         check_program(a, &list, m, d) && lower_program(m, ir);
}

/* Keep every Wasm type the same. A Nat in place of the shared-use
   Flag must still fail the source ABI before the first module byte. */
static int link_refusal(Arena *a, IrProgram policy, IrProgram provider) {
  Diag d;
  diag_init(&d);
  if (!ir_valid(&provider)) return 0;
  size_t n = provider.func_count;
  IrFunc *copy = arena_alloc(a, n * sizeof *copy);
  if (!copy || !n) return 0;
  memcpy(copy, provider.funcs, n * sizeof *copy);
  provider.funcs = copy;
  size_t i = 0;
  while (i < n && strcmp(copy[i].name, "simGate")) i++;
  IrScalar args[12];
  if (i == n || copy[i].param_count != 12 || copy[i].params[11] != IR_SCALAR_FLAG) return 0;
  memcpy(args, copy[i].params, sizeof args);
  args[11] = IR_SCALAR_NAT;
  copy[i].params = args;
  FILE *f = tmpfile();
  if (!f) return 0;
  int ok = !write_run(&policy, "anyDraft", &provider, f, &d) && d.set &&
           !strcmp(d.code, "RUN_ABI") && !strcmp(d.def, "simGate") && ftell(f) == 0;
  if (fclose(f) || !ok) {
    fputs("expected RUN_ABI at simGate before writing\n", stderr);
    return 0;
  }
  diag_init(&d);
  f = tmpfile();
  if (!f) return 0;
  ok = !write_c11(&policy, "anyDraft", &provider, f, &d) && d.set &&
       !strcmp(d.code, "RUN_ABI") && !strcmp(d.def, "simGate") && ftell(f) == 0;
  if (fclose(f) || !ok) {
    fputs("expected RUN_ABI at simGate before writing C\n", stderr);
    return 0;
  }
  return 1;
}

static int evaluate(Machine *m, const char *name, const Word *a, size_t n, Word *answer) {
  const DefInfo *def = NULL;
  const Env *env = NULL;
  for (uint32_t i = 0; i < m->def_count; i++)
    if (!strcmp(name, m->defs[i].name)) def = &m->defs[i];
  if (!def || !def->entry || !def->residual || def->entry->param_count != n) return 0;
  m->fuel = EVAL_FUEL_STEPS;
  m->def = name;
  for (size_t i = 0; i < n; i++) {
    int flag = def->entry->param_flag[i];
    if (flag && a[i] > 1) return 0;
    const Value *v = flag ? val_make(m, a[i] ? OP_FLAG_YES : OP_FLAG_NO, 0, 0, NULL, NULL, NULL)
                          : val_nat(m, a[i]);
    if (!v || !(env = env_push(m, env, v))) return 0;
  }
  const Value *v = eval_core(m, env, def->residual);
  if (!v || m->diag->set) return 0;
  if (def->entry->result_flag && (val_is(v, OP_FLAG_YES) || val_is(v, OP_FLAG_NO)))
    *answer = val_is(v, OP_FLAG_YES);
  else if (!def->entry->result_flag && v->kind == VAL_NAT) *answer = v->nat;
  else return 0;
  return 1;
}

/* Residuals only read arguments. No local allocation escapes this call. */
static Word value(Suite *s, Machine m, const char *name, const Word *a, size_t n) {
  Arena tmp;
  Word answer = 0;
  arena_init(&tmp, (size_t)16 << 20);
  m.arena = &tmp;
  if (!s->failed && !evaluate(&m, name, a, n, &answer)) {
    fprintf(stderr, "evaluation failed at %s in case %u\n", name, s->cases);
    s->failed = 1;
  }
  arena_release(&tmp);
  return answer;
}

#define EVAL(m, name, ...) value(s, m, name, (Word[]){__VA_ARGS__}, sizeof((Word[]){__VA_ARGS__}) / sizeof(Word))
#define P(name, ...) EVAL(s->provider, name, __VA_ARGS__)

static Word record(Word t, Word r, Word p, Word e, Word route, Word live, Word mode) {
  return t | (r << 24) | (p << 32) | (e << 40) | (route << 56) | (live << 58) | (mode << 61);
}

static Case normal(void) {
  Case c = {PANEL, 5, 0, 128, sizeof draft - 1, 0, 0, {0}};
  memcpy(c.text, draft, sizeof draft - 1);
  c.first = record(PANEL, 5, 0, 2, 2, 1, 0);
  c.last = record(PANEL, 5, 0, 2, 2, 1, 1);
  return c;
}

typedef struct { Word t, r, p, e, route, live, used, detached, mode; } Point;

static Point fields(Word x) {
  Point a;
  a.t = x % 16777216; x /= 16777216;
  a.r = x % 256; x /= 256;
  a.p = x % 256; x /= 256;
  a.e = x % 65536; x /= 65536;
  a.route = x % 4; x /= 4;
  a.live = x % 2; x /= 2;
  a.used = x % 2; x /= 2;
  a.detached = x % 2; x /= 2;
  a.mode = x % 4;
  return a;
}

typedef struct {
  Word caller, observed, issued, attempted, gate, debit, wrote;
} Result;

static Result interpret(Suite *s, const Case *c) {
  Result v = {6,0,0,0,0,0,0};
  if (!P("simRange", c->t, c->r, c->p, c->off, c->len)) return v;
  if (c->len > MAX_TEXT || c->off > 65536 - c->len) { s->failed = 1; return v; }
  for (size_t i = 0; i < c->len; i++)
    if (!P("simAscii", c->text[i])) return v;
  if (!EVAL(s->policy, s->entry, c->t, c->r, c->p, c->len)) {
    v.caller = 2;
    return v;
  }
  v.observed = 1;
  Point a = fields(c->first);
  Word observed = P("simCurrent", c->first, a.t, a.r, a.p, a.route, a.live);
  v.issued = observed == 0;
  v.caller = P("simSelect", observed, c->t, c->r, c->p, a.t, a.r, a.p);
  if (v.caller) return v;
  v.attempted = 1;
  Point b = fields(c->last);
  Word at = P("simPoint", c->last, b.t, b.r, b.p, b.route, b.live);
  v.gate = P("simGate", at, c->t, c->r, c->p, a.e, b.t, b.r, b.p, b.e, b.route, b.live, b.used);
  Word event = P("simDecide", at, b.mode, b.detached, v.gate);
  v.caller = P("simCaller", event);
  v.debit = P("simSpent", event);
  v.wrote = P("simWrote", event);
  return v;
}

static void hex(FILE *f, const unsigned char *p, size_t n) {
  for (size_t i = 0; i < n; i++) fprintf(f, "%02x", (unsigned)p[i]);
}

static void put(FILE *f, Word x) {
  for (int i = 0; i < 8; i++, x >>= 8) fprintf(f, "%02x", (unsigned)(x & 255));
}

/* These independent expectations catch errors even when the interpreter
   and emitter agree. The private log includes both raw replies. */
static int trial(Suite *s, Case c, Word answer, unsigned calls, Word issued, Word gate, Word wrote) {
  s->cases++;
  Result v = interpret(s, &c);
  if (s->failed || v.caller != answer || v.observed != (calls > 0) ||
      v.issued != issued || v.attempted != (calls == 2) || v.debit != v.attempted ||
      v.gate != gate || v.wrote != wrote || (wrote && c.len > MAX_TEXT)) {
    fprintf(stderr, "%s case %u, expected answer %" PRIu64 ", calls %u, issue %" PRIu64
            ", gate %" PRIu64 ", write %" PRIu64 "\n", s->entry, s->cases, answer, calls, issued, gate, wrote);
    fprintf(stderr, "got %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
            v.caller, v.observed, v.issued, v.attempted, v.gate, v.debit, v.wrote);
    return 0;
  }
  FILE *f = s->inputs;
  fprintf(f, "%" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " ",
          c.t, c.r, c.p, c.off, c.len, c.first, c.last);
  hex(f, c.text, MAX_TEXT);
  fputc('\n', f);
  f = s->answers;
  fprintf(f, "%" PRIu64 " 6 0 ", v.caller);
  put(f, v.caller);
  put(f, v.observed);
  put(f, v.observed ? c.first : 0);
  put(f, v.issued ? 16 : 0);
  put(f, v.attempted ? 32 : 0);
  put(f, v.attempted ? c.last : 0);
  put(f, v.gate);
  put(f, v.debit);
  put(f, v.wrote);
  put(f, v.wrote ? c.t : 0);
  put(f, v.wrote ? c.len : 0);
  for (size_t i = 0; i < MAX_TEXT; i++)
    fprintf(f, "%02x", (unsigned)(v.wrote && i < c.len ? c.text[i] : 0));
  if (v.observed) fputs(" c:6", f);
  if (v.attempted) fprintf(f, " e:%" PRIu64 ":6", c.first);
  fputc('\n', f);
  return !ferror(s->inputs) && !ferror(s->answers);
}

static int refusal(Suite *s, Case c) { return trial(s, c, 6, 0, 0, 0, 0); }
static int queued(Suite *s, Case c) { return trial(s, c, 8, 2, 1, 1, 1); }

static int input_cases(Suite *s) {
  Case c = normal();
  c.off = 65536;
  c.len = 0;
  if (!queued(s, c)) return 0;
  c.off++;
  if (!refusal(s, c)) return 0;
  for (size_t n = 0; n <= MAX_TEXT; n++) {
    c = normal();
    c.len = n;
    memset(c.text, ' ', MAX_TEXT);
    c.off = 65536 - n;
    if (!queued(s, c)) return 0;
    c.off++;
    if (!refusal(s, c)) return 0;
    c.off = n;
    if (!queued(s, c)) return 0;
  }
  c = normal();
  c.len = MAX_TEXT;
  c.off = 0;
  memset(c.text, '~', sizeof c.text);
  for (unsigned b = 0; b < 256; b++) {
    c.text[MAX_TEXT - 1] = (unsigned char)b;
    if (!(b >= 32 && b <= 126 ? queued(s, c) : refusal(s, c))) return 0;
  }
  for (size_t i = 0; i < MAX_TEXT; i++) {
    static const unsigned char invalid[] = {0,10,13,27,127,128,255};
    memset(c.text, 'A', MAX_TEXT);
    for (size_t k = 0; k < sizeof invalid; k++) {
      c.text[i] = invalid[k];
      if (!refusal(s, c)) return 0;
    }
  }
  c = normal();
  c.len = 33;
  if (!refusal(s, c)) return 0;
  const Word bad[] = {UINT64_C(1) << 32, failure, UINT64_MAX};
  for (size_t k = 0; k < sizeof bad / sizeof bad[0]; k++) {
    c = normal(); c.off = bad[k]; if (!refusal(s, c)) return 0;
    c = normal(); c.len = bad[k]; if (!refusal(s, c)) return 0;
    c = normal(); c.r = bad[k]; if (!refusal(s, c)) return 0;
    c = normal(); c.t = bad[k]; if (!refusal(s, c)) return 0;
    c = normal(); c.p = bad[k]; if (!refusal(s, c)) return 0;
  }
  c = normal(); c.p = 1; c.r = 0; if (!refusal(s, c)) return 0;
  c = normal(); c.r = 256; if (!refusal(s, c)) return 0;
  c = normal(); c.p = 256; if (!refusal(s, c)) return 0;
  c = normal(); c.t = 16777216; if (!refusal(s, c)) return 0;
  c = normal(); c.t = 16777215; c.r = 255; c.p = 255;
  c.first = record(c.t, c.r, c.p, 65535, 2, 1, 0);
  c.last = record(c.t, c.r, c.p, 65535, 2, 1, 1);
  return queued(s, c);
}

static int observations(Suite *s) {
  Case c;
  for (unsigned i = 0; i <= 8; i++) {
    Word reason = i && i < 8 ? i : 6;
    c = normal(); c.first = failure + i;
    if (!trial(s, c, reason, 1, 0, 0, 0)) return 0;
    c = normal(); c.last = failure + i;
    if (!trial(s, c, reason, 2, 1, 0, 0)) return 0;
  }
  for (unsigned i = 59; i < 64; i++) {
    c = normal(); c.first |= UINT64_C(1) << i;
    if (!trial(s, c, 6, 1, 0, 0, 0)) return 0;
  }
  const Word invalid[] = {UINT64_MAX, failure + 257, record(PANEL, 0, 5, 2, 2, 1, 0),
    record(PANEL, 5, 0, 2, 2, 0, 0), record(PANEL, 0, 0, 2, 0, 0, 0),
    record(0, 0, 0, 2, 3, 1, 0)};
  for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; i++) {
    c = normal(); c.first = invalid[i];
    if (!trial(s, c, 6, 1, 0, 0, 0)) return 0;
    c = normal(); c.last = invalid[i];
    if (!trial(s, c, 6, 2, 1, 0, 0)) return 0;
  }
  for (unsigned route = 0; route < 4; route++) {
    c = normal();
    c.first = record(0, 0, 0, 2, route, 0, 0);
    if (!trial(s, c, route == 2 ? 1 : 5, 1, 0, 0, 0)) return 0;
  }
  for (unsigned i = 0; i < 24; i++) {
    c = normal(); c.first ^= UINT64_C(1) << i;
    if (!trial(s, c, 6, 1, 1, 0, 0)) return 0;
    c = normal(); c.last ^= UINT64_C(1) << i;
    if (!trial(s, c, 6, 2, 1, 0, 0)) return 0;
  }
  c = normal(); c.r = 6;
  if (!trial(s, c, 6, 1, 1, 0, 0)) return 0;
  c = normal(); c.p = 9;
  if (!trial(s, c, 6, 1, 1, 0, 0)) return 0;
  c.first = record(PANEL, 5, 9, 2, 2, 1, 0);
  c.last = record(PANEL, 5, 9, 2, 2, 1, 1);
  if (!queued(s, c)) return 0;
  c.last = record(PANEL, 6, 9, 2, 2, 1, 1);
  if (!trial(s, c, 6, 2, 1, 0, 0)) return 0;
  c.last = record(PANEL, 5, 8, 2, 2, 1, 1);
  return trial(s, c, 6, 2, 1, 0, 0);
}

static int decisions(Suite *s) {
  Case c = normal();
  Word cuts[] = {
    c.first,
    record(PANEL, 5, 0, 4, 2, 1, 0),       /* away and back */
    record(REPLACEMENT, 5, 0, 4, 2, 1, 0),
    record(0, 0, 0, 3, 1, 0, 0),           /* other control */
    record(0, 0, 0, 3, 3, 0, 0),           /* broadcast */
    record(PANEL, 0, 0, 2, 2, 1, 0),      /* run ended */
    record(PANEL, 0, 0, 2, 2, 0, 0),      /* retired */
    record(PANEL, 5, 0, 1, 2, 1, 0)
  };
  for (unsigned mode = 0; mode < 4; mode++)
    for (Word used = 0; used < 2; used++)
      for (Word detached = 0; detached < 2; detached++)
        for (size_t k = 0; k < sizeof cuts / sizeof cuts[0]; k++) {
          c.last = cuts[k] | (used << 59) | (detached << 60) | ((Word)mode << 61);
          int gate = !k && !used;
          int ready = gate && !detached;
          unsigned result = !mode ? 3 : !ready ? 6 : mode == 1 ? 8 : 9;
          if (!trial(s, c, result, 2, 1, gate, ready && (mode == 1 || mode == 3))) return 0;
        }
  c.r = 0;
  c.last = record(PANEL, 0, 0, 2, 2, 1, 1);
  return queued(s, c);
}

static int policy_cases(Suite *s) {
  Case c = normal();
  if (!queued(s, c)) return 0;
  c.t = REPLACEMENT;
  if (!trial(s, c, 2, 0, 0, 0, 0)) return 0;
  c = normal(); c.len = 30; c.text[29] = '.';
  if (!trial(s, c, 2, 0, 0, 0, 0)) return 0;
  c = normal(); c.r = 0;
  return trial(s, c, 2, 0, 0, 0, 0);
}

/* A product by two overflows for every admitted length here.
   Multiplication by zero succeeds even at the maximum word. */
static int word_cases(Suite *s) {
  const Word targets[] = {0, PANEL, 16777214, 16777215};
  for (unsigned i = 0; i < sizeof targets / sizeof targets[0]; i++)
    for (Word r = 0; r < 3; r++)
      for (Word p = 0; p < 3; p++)
        for (unsigned n = 0; n <= MAX_TEXT; n++) {
          Case c = normal();
          c.t = targets[i]; c.r = r; c.p = p; c.len = n;
          memset(c.text, 'x', sizeof c.text);
          c.first = record(c.t, r, p, 65535, 2, 1, 0);
          c.last = record(c.t, r, p, 65535, 2, 1, 1);
          if (!r && p) {
            if (!refusal(s, c)) return 0;
          } else if (n == 32 || p == 2 || !r || c.t == 16777215 || (!p && c.t)) {
            if (!trial(s, c, 2, 0, 0, 0, 0)) return 0;
          } else if (!queued(s, c)) return 0;
        }
  return 1;
}

/* Independent core projections for the typed boundary tests. */
static int component_edges(Suite *s) {
  for (size_t i = 0; i < EDGE_COUNT; i++) {
    const Edge *e = &edges[i];
    Case c = normal();
    switch (e->field) {
      case PROVIDER: case ENDPOINT: case INCARNATION: c.t = e->core; break;
      case RUN_PIN: c.r = e->core; break;
      case PROMPT_PIN: c.p = e->core; break;
      case BAD_CURRENT: c.first = e->core; break;
      case BAD_EVENTS: c.last = e->core; break;
      case OFFSET: c.off = e->core; break;
    }
    if (!trial(s, c, e->result, e->calls, e->issued, e->gate, e->wrote)) return 0;
  }
  return 1;
}

int main(int argc, char **argv) {
  Suite s = {0};
  Arena a;
  Diag d;
  IrProgram provider, policy;
  int extra = argc == 3 && !strcmp(argv[2], "--edges");
  int component = extra || (argc == 3 && !strcmp(argv[2], "--component"));
  if (argc != 2 && !component && !(argc == 3 && !strcmp(argv[2], "--c11"))) return 2;
  s.entry = argv[1];
  int words = !strcmp(s.entry, "wordPolicy");
  arena_init(&a, (size_t)1 << 30);
  diag_init(&d);
  s.inputs = fopen(component ? "build/check/component/run.in" :
                   argc == 3 ? "build/check/native/run.in" : "build/check/run.in", "w");
  s.answers = fopen(component ? "build/check/component/run.answers" :
                    argc == 3 ? "build/check/native/run.answers" : "build/check/run.answers", "w");
  int ok = s.inputs && s.answers && load(&a, &d, &s.provider, "provider/simulator.lang", &provider) &&
           load(&a, &d, &s.policy, words ? "test/run/word.lang" : "provider/draft.lang", &policy);
  if (ok && extra) ok = !strcmp(s.entry, "anyDraft") && component_edges(&s);
  else if (ok && !strcmp(s.entry, "anyDraft"))
    ok = link_refusal(&a, policy, provider) && input_cases(&s) && observations(&s) && decisions(&s);
  else if (ok && !strcmp(s.entry, "reviewThis")) ok = policy_cases(&s);
  else if (ok && words) ok = word_cases(&s);
  else ok = 0;
  if (s.inputs && fclose(s.inputs)) ok = 0;
  if (s.answers && fclose(s.answers)) ok = 0;
  if (d.set) diag_print(&d, stderr);
  arena_release(&a);
  if (!ok || d.set || s.failed || !s.cases) return 1;
  printf("%u cases\n", s.cases);
  return 0;
}
