/* Exercise the same checked draft on the evaluator, core WebAssembly,
   hosted C11 and the component. Keep every input and output private. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../commands.h"

#define ROOT "build/check/component/"
#define DRAFT "provider/draft.lang"
#define WORLD "component/world.wit"
#define HOST "build/component-host"
#define CHECKED "build/component-checked"
#define TEMPLATE ROOT "template.wasm"
#define MARKER ROOT "keep.wasm"

static int laws(void) {
  const char *parts[] = {"build/check/run-worked.lang", "test/component/model.lang",
                         "test/component/laws.lang", NULL};
  const char *unit = ROOT "laws.lang";
  if (!assemble(unit, parts) || !OK(compiler, "check", unit) || !expected(unit, "ok\n") ||
      !OK(compiler, "abi", unit) || !expected(unit, "")) return 0;
  FILE *f = fopen("test/component/expect.txt", "r");
  if (!f) return fail("cannot read component refusals");
  char name[64], code[64], subject[64], line[224], extra;
  unsigned count = 0;
  int ok = 1;
  while (ok && fgets(line, sizeof line, f)) {
    char part[96], file[96];
    if (sscanf(line, "%63s %63s %63s %c", name, code, subject, &extra) != 3) {
      ok = 0;
      break;
    }
    snprintf(part, sizeof part, "test/component/%s", name);
    snprintf(file, sizeof file, ROOT "%s", name);
    const char *bad[] = {unit, part, NULL};
    ok = assemble(file, bad) && CALL(1, code, compiler, "check", file) &&
         refused_at(file, code, subject);
    count++;
  }
  if (ferror(f)) ok = 0;
  if (fclose(f) || !ok || count != 7) return fail("incomplete component refusals");
  puts("component: laws, empty proof ABI and 7 false claims checked");
  return 1;
}

/* Check the whole envelope as well as module zero. Decode at most
   four bytes for a core smaller than 48 MiB. Require exact lengths. */
static int same_bytes(FILE *a, FILE *b, unsigned count) {
  for (unsigned i = 0; i < count; i++) {
    int c = fgetc(a);
    if (c == EOF || c != fgetc(b)) return 0;
  }
  return 1;
}

static int identical(FILE *component, FILE *core, FILE *adapter) {
  const unsigned char header[] = {0, 'a', 's', 'm', 13, 0, 1, 0, 1};
  for (size_t i = 0; i < sizeof header; i++)
    if (fgetc(component) != header[i] || fgetc(adapter) != header[i]) return 0;
  if (fgetc(adapter) != 8 || fseek(adapter, 8, SEEK_CUR)) return 0;
  unsigned size = 0;
  for (unsigned shift = 0; shift < 28; shift += 7) {
    int b = fgetc(component);
    if (b == EOF) return 0;
    size |= (unsigned)(b & 127) << shift;
    if (b < 128) {
      if ((!b && shift) || size < 8 || size >= 48 * 1024 * 1024 ||
          !same_bytes(component, core, size) || fgetc(core) != EOF) return 0;
      int c;
      while ((c = fgetc(adapter)) != EOF)
        if (c != fgetc(component)) return 0;
      return fgetc(component) == EOF && !ferror(component) && !ferror(adapter) && !ferror(core);
    }
  }
  return 0;
}

static int identity(const char *file, const char *core) {
  FILE *a = fopen(file, "rb"), *b = fopen(core, "rb"), *c = fopen(TEMPLATE, "rb");
  int ok = a && b && c && identical(a, b, c);
  if (a && fclose(a)) ok = 0;
  if (b && fclose(b)) ok = 0;
  if (c && fclose(c)) ok = 0;
  return ok || fail("component differs from %s or the checked adapter", core);
}

static int surface(const char *file, const char *core) {
  static char spec[sizeof out];
  const char source[] = "package usher:draft@0.2.0;\n\nworld session {\n";
  const char actual[] = "package root:component;\n\nworld root {\n";
  if (!identity(file, core) ||
      !OK("wasm-tools", "validate", "--features=-all,wasm2,component-model", file) ||
      !OK("wasm-tools", "component", "targets", "--world", "session", WORLD, file) ||
      !OK("wasm-tools", "component", "wit", WORLD)) return 0;
  memcpy(spec, out, strlen(out) + 1);
  if (!OK("wasm-tools", "component", "wit", file)) return 0;
  if (strncmp(spec, source, strlen(source)) || strncmp(out, actual, strlen(actual)) ||
      strcmp(spec + strlen(source), out + strlen(actual))) return fail("unexpected WIT in %s", file);
  return 1;
}

static int compare_batch(const char *entry, const char *file, const char *core,
                         unsigned count, int extra) {
  const char *mode = extra ? "--edges" : "--component";
  const char *name = extra ? "edges" : entry;
  const char *header = "sim.current.function sim.events.function run.function memory.memory\n";
  char input[96], answers[96], native[96], rows[32];
  snprintf(input, sizeof input, ROOT "%s.in", name);
  snprintf(answers, sizeof answers, ROOT "%s.answers", name);
  snprintf(native, sizeof native, "build/check/native/%s.c", entry);
  snprintf(rows, sizeof rows, "%u cases\n", count);
  if (!OK("build/run-cases", entry, mode) || !expected(name, rows) ||
      !read_file(ROOT "run.in", out, sizeof out) || !write_file(input, out) ||
      !read_file(ROOT "run.answers", out, sizeof out) || !write_file(answers, out)) return 0;
  const char *wasm[] = {"node", "test/run-wasm.mjs", core, "--sim", NULL};
  const char *c[] = {ROOT "native", "batch", NULL};
  if (!run(input, wasm, 0, NULL) || strncmp(out, header, strlen(header)) ||
      !compare_rows(core, input, answers, count, out + strlen(header)) ||
      !OK("tcc", "-std=c11", "-Wall", "-Werror", native, "test/native/host.c", "-o", c[0]) ||
      !run(input, c, 0, NULL) || !compare_rows(native, input, answers, count, out)) return 0;
  const char *hosts[] = {HOST, CHECKED};
  for (unsigned i = 0; i < 2; i++) {
    const char *cmd[] = {hosts[i], file, extra ? "--edges" : NULL, NULL};
    if (!run(input, cmd, 0, NULL) || !compare_rows(hosts[i], input, answers, count, out)) return 0;
  }
  printf("component %s: %u results, effects and traces agree\n", name, count);
  return 1;
}

static int policy(const char *source, const char *entry, const char *core, unsigned count) {
  char file[96];
  snprintf(file, sizeof file, ROOT "%s.wasm", entry);
  return OK(compiler, "build", source, "--component", "--run", entry, "-o", file) &&
         surface(file, core) && compare_batch(entry, file, core, count, 0);
}

static int kept(void) {
  return read_file(MARKER, out, sizeof out) && expected(MARKER, "old\n");
}

static int refusals(void) {
  const char *wrong[] = {"shortPolicy", "returnsWord", "wantsFlag", "justProof", "missing"};
  const char *file = "test/run/wrong-abi.lang", *leak = "test/run/proof-input.lang";
  const char *unsafe = "build/check/run-unsafe.lang";
  if (!write_file(MARKER, "old\n")) return 0;
  for (unsigned i = 0; i < sizeof wrong / sizeof wrong[0]; i++)
    if (!CALL(1, "RUN_POLICY", compiler, "build", file, "--component", "--run", wrong[i], "-o", MARKER) ||
        !refused_at(file, "RUN_POLICY", wrong[i]) || !kept()) return 0;
  return CALL(1, "REFUSE_ERASURE", compiler, "build", leak, "--component", "--run", "viaProof", "-o", MARKER) &&
         refused_at(leak, "REFUSE_ERASURE", "viaProof") && kept() &&
         CALL(1, "SAFETY_OVERFLOW", compiler, "build", unsafe, "--component", "--run", "anyDraft", "-o", MARKER) &&
         refused_at(unsafe, "SAFETY_OVERFLOW", "tooLarge") && kept() &&
         CALL(2, "USAGE", compiler, "build", DRAFT, "-o", MARKER, "--component") &&
         CALL(2, "USAGE", compiler, "build", DRAFT, "-o", MARKER, "--component", "--run") &&
         CALL(2, "USAGE", compiler, "build", DRAFT, "-o", MARKER, "--run", "--component") &&
         CALL(2, "USAGE", compiler, "build", DRAFT, "-o", MARKER, "--component", "--run", "anyDraft", "--c11") &&
         CALL(2, "USAGE", compiler, "build", DRAFT, "--runtime", "--component", "--run", "anyDraft", "-o", MARKER) &&
         CALL(2, "USAGE", compiler, "build", DRAFT, "--component", "--component", "--run", "anyDraft", "-o", MARKER) &&
         CALL(2, "IO", compiler, "build", DRAFT, "--component", "--run", "anyDraft", "-o", MARKER "/a") &&
         CALL(2, "IO", compiler, "build", DRAFT, "--component", "--run", "anyDraft", "-o", ROOT ".") && kept();
}

/* Run the real core validator. Substitute only wasm-tools. */
static int faults(void) {
  const char *steps[] = {"parse", "header", "validate", "component"};
  const char *why[] = {"failed at parse", "cannot assemble", "failed at validate", "failed at targets"};
  const char *path = getenv("PATH");
  char saved[8192], search[8192], dir[] = ROOT "tools-XXXXXX", tool[96];
  if (!path || strlen(path) + sizeof dir + 1 > sizeof search) return fail("test PATH");
  strcpy(saved, path);
  if (!OK("tcc", "-std=c99", "-Wall", "-Werror", "test/component/fault.c", "-o", ROOT "fault") ||
      !mkdtemp(dir)) return 0;
  snprintf(tool, sizeof tool, "%s/wasm-tools", dir);
  snprintf(search, sizeof search, "%s:%s", dir, saved);
  int ok = !link(ROOT "fault", tool) && !setenv("PATH", search, 1);
  for (unsigned i = 0; ok && i < sizeof steps / sizeof steps[0]; i++) {
    const char *code = i == 1 ? "COMPONENT_WRAP" : "COMPONENT_TOOL";
    fprintf(trace, "\nfault %s\n", steps[i]);
    ok = !setenv("USHER_TEST_STEP", steps[i], 1) &&
         CALL(2, code, compiler, "build", DRAFT, "--component", "--run", "anyDraft", "-o", MARKER) &&
         strstr(err, why[i]) && kept();
  }
  if (setenv("PATH", saved, 1) || unsetenv("USHER_TEST_STEP")) ok = 0;
  if (unlink(tool) || rmdir(dir)) ok = 0;
  return ok || fail("tool failure or component output preservation");
}

static int controls(const char *file) {
  const char *wrong = ROOT "wrong.wit", *extra = ROOT "with space/-extra.wasm";
  const char *sibling = ROOT "with space/-extra.wasm.tmp";
  if (mkdir(ROOT "with space", 0700) && errno != EEXIST) return 0;
  if (!write_file(sibling, "sibling\n") ||
      !OK(compiler, "build", "build/check/run-extra.lang", "--run", "anyDraft", "-o", extra, "--component") ||
      !OK("cmp", file, extra) || !read_file(sibling, out, sizeof out) || !expected(sibling, "sibling\n") ||
      !read_file(WORLD, out, sizeof out)) return 0;
  char *result = strstr(out, "-> report;");
  if (!result) return fail("missing return type in test world");
  strcpy(result, "-> u64;\n}\n");
  if (!write_file(wrong, out) || !OK("wasm-tools", "component", "wit", wrong) ||
      !CALL(1, NULL, "wasm-tools", "component", "targets", "--world", "session", wrong, file) ||
      !strstr(err, "expected u64, found record") ||
      !CALL(1, NULL, "wasm-tools", "component", "targets", "--world", "session", WORLD, "build/check/draft.wasm") ||
      !strstr(err, "expected a version header for a component")) return 0;
  const char *input = "test/run/draft.txt";
  const char *missing[] = {HOST, file, "--omit-events", NULL};
  const char *probe[] = {HOST, file, "--prefixes", NULL};
  const char *prefixes = "pending current, reads 1, nested 6\npending events, reads 2, nested 6\n";
  char first[2048];
  if (!read_file(ROOT "reviewThis.answers", first, sizeof first)) return 0;
  char *end = strchr(first, '\n');
  if (!end) return 0;
  end[1] = 0;
  return run(input, missing, 1, NULL) && !*out && strstr(err, "events") &&
         strstr(err, "function implementation is missing") &&
         run(input, probe, 0, NULL) && !strncmp(out, prefixes, strlen(prefixes)) &&
         !strcmp(out + strlen(prefixes), first);
}

void component_checks(void) {
  const char *file = ROOT "anyDraft.wasm", *core = "build/check/draft.wasm";
  if (!laws() || !refusals() ||
      !OK("wasm-tools", "parse", "component/session.wat", "-o", TEMPLATE) || !faults() ||
      !policy(DRAFT, "reviewThis", "build/check/review.wasm", 4) ||
      !policy("build/check/run-word.lang", "wordPolicy", "build/check/word.wasm", 1188) ||
      !policy(DRAFT, "anyDraft", core, 823) ||
      !compare_batch("anyDraft", file, core, 24, 1) || !controls(file)) {
    if (!failures) fail("component check incomplete (see " ROOT "commands.txt)");
    return;
  }
  puts("component: WIT, core identity, proof erasure, prefixes, reentry and refusals passed");
  puts("component: TinyCC and sanitized Clang hosts agree with evaluator, Wasm and C11");
}
