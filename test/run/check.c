/* Build both readings of the same provider. There is no extraction
   from the kernel. Only independently checked scalar code can run. */
#include <stdio.h>
#include <string.h>
#include "../commands.h"

#define ROOT "build/check/"
#define SOURCE "provider/simulator.lang"
#define EXAMPLE "provider/draft.lang"

static int mirror(void) {
  static char source[16384], proof[32768];
  size_t used = 0;
  unsigned defs = 0;
  if (!read_file(SOURCE, source, sizeof source)) return 0;
  for (char *s = source; *s; ) {
    char *end = strchr(s, '\n');
    if (!end) return fail("missing newline in %s", SOURCE);
    *end = 0;
    int n;
    if (!strncmp(s, "def ", 4)) {
      char *start = strstr(s, " : "), *body = strstr(s, " :=");
      if (!start || !body || start + 3 >= body) return fail("expected a scalar signature in %s", s);
      *body = 0;
      n = snprintf(proof + used, sizeof proof - used, "%.*sProof (%s) :=%s\n",
                   (int)(start + 3 - s), s, start + 3, body + 3);
      defs++;
    } else n = snprintf(proof + used, sizeof proof - used, "%s\n", s);
    if (n < 0 || (size_t)n >= sizeof proof - used) return fail("large provider");
    used += (size_t)n;
    s = end + 1;
  }
  return defs ? write_file(ROOT "run-lib.lang", proof) : fail("empty provider");
}

int run_sources(void) {
  const char *laws[] = {
    "test/run/ranges.lang", "test/run/text.lang", "test/run/error.lang",
    "test/run/issue.lang", "test/run/gate.lang", "test/run/decision.lang", NULL
  };
  const char *policy[] = {EXAMPLE, "test/run/policy.lang", NULL};
  const char *words[] = {"test/run/word.lang", "test/run/word-laws.lang", NULL};
  const char *worked[] = {
    ROOT "worked-lib.lang", ROOT "run-history.lang", ROOT "run-lib.lang",
    "test/run/worked.lang", "test/run/transition.lang", "test/run/cuts.lang", NULL
  };
  if (!mirror() || !assemble(ROOT "run-use.lang", laws) ||
      !assemble(ROOT "run-policy.lang", policy) || !assemble(ROOT "run-word.lang", words) ||
      !assemble(ROOT "run-worked.lang", worked)) return 0;
  const char *files[] = {SOURCE, ROOT "run-policy.lang", ROOT "run-word.lang"};
  for (unsigned i = 0; i < sizeof files / sizeof files[0]; i++)
    if (!OK(compiler, "check", files[i]) || !expected(files[i], "ok\n") ||
        !store_program(files[i], 0)) return 0;
  return OK(compiler, "check", ROOT "run-worked.lang") && expected("worked draft", "ok\n") &&
         store_program(ROOT "run-worked.lang", 1);
}

static int refusals(void) {
  const char *wrong[] = {"shortPolicy", "returnsWord", "wantsFlag", "justProof", "missing"};
  const char *path = ROOT "run-keep.wasm";
  const char *file = "test/run/wrong-abi.lang";
  const char *leak = "test/run/proof-input.lang";
  const char *unsafe[] = {EXAMPLE, "test/safety/add-max.lang", NULL};
  static const char marker[] = "untouched\n";
  if (!OK(compiler, "check", file) || !write_file(path, marker)) return 0;
  for (unsigned i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
    if (!CALL(1, "RUN_POLICY", compiler, "build", file, "--run", wrong[i], "-o", path) ||
        !refused_at(file, "RUN_POLICY", wrong[i])) return 0;
  }
  if (!CALL(1, "REFUSE_ERASURE", compiler, "check", leak) ||
      !refused_at(leak, "REFUSE_ERASURE", "viaProof") ||
      !CALL(1, "REFUSE_ERASURE", compiler, "build", leak, "--run", "viaProof", "-o", path) ||
      !refused_at(leak, "REFUSE_ERASURE", "viaProof")) return 0;
  if (!assemble(ROOT "run-unsafe.lang", unsafe) ||
      !CALL(1, "SAFETY_OVERFLOW", compiler, "build", ROOT "run-unsafe.lang", "--run", "anyDraft", "-o", path) ||
      !refused_at("run-unsafe", "SAFETY_OVERFLOW", "tooLarge")) return 0;
  if (!CALL(2, "USAGE", compiler, "build", EXAMPLE, "-o", path, "--run") ||
      !CALL(2, "USAGE", compiler, "build", EXAMPLE, "-o", path, "--run", "anyDraft", "--runtime") ||
      !CALL(2, "USAGE", compiler, "build", EXAMPLE, "--run", "anyDraft", "--run", "reviewThis", "-o", path))
    return 0;
  char text[32];
  return (read_file(path, text, sizeof text) && !strcmp(text, marker)) || fail("overwrote %s", path);
}

/* Inspect actual binary signatures and all visible names, including
   unexpected ones. A raw i64 does not suffice to check a Flag result. */
static int surface(const char *path) {
  const char *need[] = {
    "type[0] () -> i64\n", "type[1] (i64) -> i64\n",
    "type[2] (i64, i64, i64, i64, i64) -> i64\n", "Import[2]:",
    "func[0] sig=0 <sim.current> <- sim.current", "func[1] sig=1 <sim.events> <- sim.events",
    "func[2] sig=2 <run>", "Memory[1]:", "memory[0] pages: initial=1 max=1", "Export[2]:",
    "func[2] <run> -> \"run\"", "memory[0] -> \"memory\""
  };
  if (!OK("wasm-validate", path) || !OK("wasm-objdump", "-x", path)) return 0;
  for (unsigned i = 0; i < sizeof need / sizeof need[0]; i++)
    if (!strstr(out, need[i])) return fail("%s lacks %s", path, need[i]);
  if (!OK("wasm-objdump", "-d", path)) return 0;
  const char *bad[] = {"unreachable", "call_indirect", "memory.grow", "loop", "div_s", "rem_", "br_table"};
  for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++)
    if (strstr(out, bad[i])) return fail("unexpected %s in %s", bad[i], path);
  return 1;
}

static int line(const char *p, char *dest, size_t size) {
  const char *end = strchr(p, '\n');
  if (!end || (size_t)(end - p) >= size) return 0;
  memcpy(dest, p, (size_t)(end - p));
  dest[end - p] = 0;
  return 1;
}

static int compare(const char *entry, unsigned cases, const char *actual) {
  static char input[sizeof out], answers[sizeof out];
  char one[512], correct[512], got[512];
  if (!read_file(ROOT "run.in", input, sizeof input) ||
      !read_file(ROOT "run.answers", answers, sizeof answers)) return 0;
  fprintf(trace, "\ninputs %s\n%sanswers\n%s", entry, input, answers);
  if (!strcmp(entry, "reviewThis")) {
    char sample[512];
    if (!read_file("test/run/draft.txt", sample, sizeof sample) ||
        !strchr(sample, '\n') || strncmp(input, sample, strlen(sample)))
      return fail("worked sample differs from %s input", entry);
  }
  const char *args = input, *want = answers;
  for (unsigned i = 1; i <= cases; i++) {
    if (!line(args, one, sizeof one) || !line(want, correct, sizeof correct) ||
        !line(actual, got, sizeof got)) return fail("missing or long %s case %u", entry, i);
    if (strcmp(correct, got))
      return fail("%s case %u\ninput %s\nexpected %s\nactual %s", entry, i, one, correct, got);
    args += strlen(one) + 1;
    want += strlen(correct) + 1;
    actual += strlen(got) + 1;
  }
  return (!*args && !*want && !*actual) || fail("extra %s cases", entry);
}

static int exercise(const char *file, const char *entry, const char *path, unsigned n) {
  static const char names[] = "sim.current.function sim.events.function run.function memory.memory\n";
  char count[32];
  if (!OK(compiler, "build", file, "-o", path, "--run", entry) ||
      !surface(path) || !OK("build/run-cases", entry)) return 0;
  snprintf(count, sizeof count, "%u cases\n", n);
  if (!expected(entry, count)) return 0;
  if (!run(ROOT "run.in", (const char *[]){"node", "test/run-wasm.mjs", path, "--sim", NULL}, 0, NULL))
    return 0;
  if (strncmp(out, names, strlen(names))) return fail("unexpected interface in %s", path);
  if (!compare(entry, n, out + strlen(names))) return 0;
  printf("run %s: %u results, effects and traces agree\n", entry, n);
  return 1;
}

void run_modules(void) {
  const char *variants[] = {EXAMPLE, "test/run/extra.lang", NULL};
  if (!refusals() || !exercise(EXAMPLE, "reviewThis", ROOT "review.wasm", 4) ||
      !exercise(ROOT "run-word.lang", "wordPolicy", ROOT "word.wasm", 1188) ||
      !exercise(EXAMPLE, "anyDraft", ROOT "draft.wasm", 823)) return;
  if (!assemble(ROOT "run-extra.lang", variants) ||
      !OK(compiler, "build", ROOT "run-extra.lang", "--run", "anyDraft", "-o", ROOT "extra.wasm") ||
      !OK("cmp", ROOT "draft.wasm", ROOT "extra.wasm")) return;
  puts("run: policy refusals, checked ABI and proof erasure passed");
}
