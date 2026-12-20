/* Compare complete typed grids and raw session traces. Read inputs
   from the evaluator controls. Never paste user names into C. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../commands.h"

#define ROOT "build/check/native/"
#define CLANG "clang", "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic-errors", "-Wconversion", "-Wvla"
#define SAN "-O1", "-fsanitize=address,undefined", "-fno-sanitize-recover=all"
#define DRIVER "test/native/host.c"
#define DRAFT "provider/draft.lang"

enum { MAX_ENTRIES = 1024, MAX_PARAMS = 16 };

/* Ignore compiler instrumentation here. Check all external symbols,
   including undefined ones. The sanitizer build is separate. */
static int surface(const char *file, unsigned entries, int is_draft) {
  const char *names[] = {"usher_current", "usher_events", "usher_memory", "usher_run"};
  unsigned seen[MAX_ENTRIES] = {0}, limit = is_draft ? 4 : entries;
  if (!OK(CLANG, "-O0", "-fno-stack-protector", "-fno-stack-check", "-c", file, "-o", ROOT "surface.o") ||
      !OK("nm", "-g", "-P", ROOT "surface.o")) return 0;
  char *save = NULL;
  for (char *p = strtok_r(out, "\n", &save); p; p = strtok_r(NULL, "\n", &save)) {
    char symbol[128], kind;
    if (sscanf(p, "%127s %c", symbol, &kind) != 2) return fail("bad nm row %s", p);
    const char *name = symbol + (*symbol == '_');
    unsigned i;
    for (i = 0; i < limit; i++) {
      char scalar[32];
      snprintf(scalar, sizeof scalar, "usher_f%u", i);
      if (!strcmp(name, is_draft ? names[i] : scalar)) break;
    }
    if (i == limit || seen[i]++) return fail("unexpected external %s in %s", symbol, file);
    const char *types = !is_draft || i == 3 ? "T" : i == 2 ? "BSD" : "U";
    if (!strchr(types, kind)) return fail("unexpected kind %c for %s in %s", kind, symbol, file);
  }
  for (unsigned i = 0; i < limit; i++) if (!seen[i]) return fail("missing external %u in %s", i, file);
  return 1;
}

int compare_rows(const char *file, const char *input, const char *answers, unsigned n,
                 const char *actual) {
  static char cases[sizeof out], wants[sizeof out];
  if (!read_file(input, cases, sizeof cases) || !read_file(answers, wants, sizeof wants)) return 0;
  char *row = cases, *want = wants;
  for (unsigned i = 1; i <= n; i++) {
    char *next = strchr(row, '\n'), *end = strchr(want, '\n');
    const char *got = strchr(actual, '\n');
    if (!next || !end || !got) return fail("%s missing case %u", file, i);
    if (end - want != got - actual || memcmp(want, actual, (size_t)(end - want))) {
      *next = *end = 0;
      return fail("%s case %u\ninput %s\nexpected %s\nactual %.*s",
                  file, i, row, want, (int)(got - actual), actual);
    }
    row = next + 1;
    want = end + 1;
    actual = got + 1;
  }
  return (!*row && !*want && !*actual) || fail("extra data for %s", file);
}

static int exercise(const char *file, const char *host, const char *input, const char *answers,
                    unsigned n, unsigned entries, int is_draft) {
  const char *exe = ROOT "probe";
  const char *args[] = {exe, is_draft ? "batch" : NULL, NULL};
  const char *tiny[] = {"tcc", "-std=c11", "-Wall", "-Werror", file, host, "-o", exe, NULL};
  const char *strict[] = {CLANG, "-O2", file, host, "-o", exe, NULL};
  const char *checked[] = {CLANG, SAN, file, host, "-o", exe, NULL};
  const char **builds[] = {tiny, strict, checked};
  if (!surface(file, entries, is_draft) ||
      !OK(CLANG, "-fsyntax-only", "-include", host, file)) return 0;
  for (unsigned i = 0; i < sizeof builds / sizeof builds[0]; i++) {
    if (remove(exe) && errno != ENOENT) return fail("cannot remove %s", exe);
    if (!run(NULL, builds[i], 0, NULL)) return 0;
    if (is_draft && builds[i] == checked) {
      if (!OK("nm", "-g", exe)) return 0;
      if (!strstr(out, "__asan_init") || !strstr(out, "__ubsan_handle_"))
        return fail("missing sanitizer instrumentation for %s", file);
    }
    if (!run(is_draft ? input : NULL, args, 0, NULL) ||
        !compare_rows(file, input, answers, n, out)) return 0;
  }
  return 1;
}

/* One typed call per entry in the bridge. Keep even the largest
   Cartesian product as data. Rows contain only checked decimal words. */
static int bridge(FILE *host, FILE *in, const char *abi, unsigned n, unsigned *entries) {
  unsigned arity[MAX_ENTRIES] = {0}, seen[MAX_ENTRIES] = {0};
  *entries = 0;
  for (const char *p = abi; *p; p++) if (*p == '\n') (*entries)++;
  if (*entries > MAX_ENTRIES || (!*entries != !n)) return 0;
  if (!n) return fputs("int main(void) { return 0; }\n", host) >= 0;
  fputs("#include <stdint.h>\n#include <stdio.h>\n"
        "static const struct { unsigned id; uint64_t a[16]; } rows[] = {\n", host);
  char line[512];
  for (unsigned r = 0; r < n; r++) {
    if (!fgets(line, sizeof line, in) || !strchr(line, '\n')) return 0;
    size_t len = strcspn(line, " \n");
    const char *p = abi;
    unsigned id = 0;
    while (*p && (strcspn(p, "\n") != len || strncmp(p, line, len))) {
      p = strchr(p, '\n');
      if (!p) return 0;
      p++;
      id++;
    }
    if (id >= *entries) return 0;
    fprintf(host, "{%u, {", id);
    unsigned argc = 0;
    char *s = line + len;
    while (*s == ' ') {
      s++;
      if (argc == MAX_PARAMS || *s < '0' || *s > '9') return 0;
      errno = 0;
      uintmax_t x = strtoumax(s, &s, 10);
      if (errno || x > UINT64_MAX) return 0;
      fprintf(host, "%s%" PRIuMAX "ULL", argc ? ", " : "", x);
      argc++;
    }
    if (*s != '\n' || (seen[id] && arity[id] != argc)) return 0;
    if (!argc) fputc('0', host);
    fputs("}},\n", host);
    arity[id] = argc;
    seen[id] = 1;
  }
  fputs("};\n", host);
  for (unsigned i = 0; i < *entries; i++) {
    if (!seen[i]) return 0;
    fprintf(host, "extern uint64_t usher_f%u(", i);
    if (!arity[i]) fputs("void", host);
    for (unsigned j = 0; j < arity[i]; j++) fputs(j ? ", uint64_t" : "uint64_t", host);
    fputs(");\n", host);
  }
  fputs("int main(void) {\n  for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {\n"
        "    switch (rows[i].id) {\n", host);
  for (unsigned i = 0; i < *entries; i++) {
    fprintf(host, "    case %u: printf(\"%%llu\\n\", (unsigned long long)usher_f%u(", i, i);
    for (unsigned j = 0; j < arity[i]; j++) fprintf(host, "%srows[i].a[%u]", j ? ", " : "", j);
    fputs(")); break;\n", host);
  }
  fputs("    default: return 1;\n    }\n  }\n  return ferror(stdout) || fflush(stdout);\n}\n", host);
  return fgetc(in) == EOF && !ferror(in) && !ferror(host);
}

static int check_scalar(const char *path, const char *abi, const char *calls,
                        const char *answers, unsigned count) {
  char runner[288];
  snprintf(runner, sizeof runner, "%s-host.c", calls);
  unsigned entries = 0;
  FILE *in = fopen(calls, "r"), *host = fopen(runner, "w");
  int ok = in && host && bridge(host, in, abi, count, &entries);
  if (in && fclose(in)) ok = 0;
  if (host && fclose(host)) ok = 0;
  if (!ok) return fail("cannot prepare %s", runner);
  return exercise(path, runner, calls, answers, count, entries, 0);
}

void native_scalar(const char *source, const char *abi, const char *calls,
                   const char *answers, unsigned count) {
  char path[288];
  snprintf(path, sizeof path, "%s.c", calls);
  if (OK(compiler, "build", source, "--c11", "-o", path))
    check_scalar(path, abi, calls, answers, count);
}

static int bounds(void) {
  const char *parts[] = {"test/native/deep.lang", "test/native/deep-laws.lang", NULL};
  const char *ref = ROOT "deep.lang", *input = ROOT "deep.calls", *answers = ROOT "deep.answers";
  if (!assemble(ref, parts) || !OK(compiler, "check", ref) || !expected(ref, "ok\n") ||
      !OK(compiler, "eval", ref, "deepLimit", "1") || !expected(ref, "32\n") ||
      !OK(compiler, "eval", ref, "deepLimit", "0") || !expected(ref, "18446744073709551615\n") ||
      !CALL(2, "EVAL_ARGS", compiler, "eval", ref, "deepLimit", "2") ||
      !write_file(input, "deepLimit 1\ndeepLimit 0\ndeepLimit 2\n") ||
      !write_file(answers, "32\n18446744073709551615\n0\n") || !OK("build/native-bounds") ||
      !OK("wasm-validate", ROOT "deep.wasm") ||
      !run(input, (const char *[]){"node", "test/run-wasm.mjs", ROOT "deep.wasm", "-", NULL}, 0, NULL) ||
      !compare_rows("boundary Wasm", input, answers, 3, out) ||
      !check_scalar(ROOT "deep.c", "deepLimit\n", input, answers, 3)) return 0;
  puts("C11 direct IR: 3 boundary calls and 3 limit refusals passed");
  return 1;
}

static int laws(void) {
  const char *model[] = {"build/check/run-worked.lang", "test/native/model.lang",
                         "test/native/laws.lang", NULL};
  const char *unit = ROOT "laws.lang";
  if (!assemble(unit, model) || !OK(compiler, "check", unit) || !expected(unit, "ok\n") ||
      !OK(compiler, "abi", unit) || !expected(unit, "") ||
      !OK(compiler, "build", unit, "--c11", "-o", ROOT "laws.c") ||
      !surface(ROOT "laws.c", 0, 0)) return 0;
  FILE *f = fopen("test/native/expect.txt", "r");
  if (!f) return fail("cannot open native expectations");
  char line[192], name[64], code[64], def[64], extra;
  unsigned count = 0;
  while (fgets(line, sizeof line, f)) {
    if (sscanf(line, "%63s %63s %63s %c", name, code, def, &extra) != 3) break;
    char part[96], path[96];
    snprintf(part, sizeof part, "test/native/%s", name);
    snprintf(path, sizeof path, ROOT "%s", name);
    const char *parts[] = {unit, part, NULL};
    if (!assemble(path, parts) || !CALL(1, code, compiler, "check", path) ||
        !refused_at(path, code, def)) break;
    count++;
  }
  int ok = feof(f) && !ferror(f) && count == 3;
  if (fclose(f) || !ok) return fail("incomplete native refusals");
  return 1;
}

static int refusals(void) {
  const char *path = ROOT "keep.c", *file = "test/run/wrong-abi.lang";
  const char *wrong[] = {"shortPolicy", "returnsWord", "wantsFlag", "justProof", "missing"};
  const char *leak = "test/run/proof-input.lang", *unsafe = "build/check/run-unsafe.lang";
  if (!write_file(path, "old\n")) return 0;
  for (unsigned i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
    if (!CALL(1, "RUN_POLICY", compiler, "build", file, "--c11", "--run", wrong[i], "-o", path) ||
        !refused_at(file, "RUN_POLICY", wrong[i])) return 0;
  }
  if (!CALL(1, "REFUSE_ERASURE", compiler, "build", leak, "--c11", "--run", "viaProof", "-o", path) ||
      !refused_at(leak, "REFUSE_ERASURE", "viaProof") ||
      !CALL(1, "SAFETY_OVERFLOW", compiler, "build", unsafe, "--c11", "--run", "anyDraft", "-o", path) ||
      !refused_at(unsafe, "SAFETY_OVERFLOW", "tooLarge") ||
      !CALL(1, "SAFETY_OVERFLOW", compiler, "build", unsafe, "--c11", "-o", path) ||
      !refused_at(unsafe, "SAFETY_OVERFLOW", "tooLarge") ||
      !CALL(2, "USAGE", compiler, "build", DRAFT,"--c11", "--runtime", "-o", path) ||
      !CALL(2, "USAGE", compiler, "build", DRAFT,"--c11", "--c11", "-o", path) ||
      !CALL(2, "USAGE", compiler, "build", DRAFT,"-o", path, "--c11", "--run") ||
      !CALL(2, "IO", compiler, "build", DRAFT,"--c11", "-o", ROOT "keep.c/out.c") ||
      !CALL(2, "IO", compiler, "build", DRAFT,"--c11", "-o", ROOT ".")) return 0;
  return read_file(path, out, sizeof out) && expected(path, "old\n");
}

/* No validator, then a wrong result, then successful compiler exits
   with no executable. Only this test process and its children see
   the temporary search path. Check the destination each time. */
static int tool_failures(void) {
  const char *path = ROOT "keep.c", *source = "test/native/words.lang";
  const char *tools[] = {NULL, "node", "tcc", "clang"};
  const char *codes[] = {"IO", "C11_COMPARE", "C11_TOOL", "C11_TOOL"};
  const char *why[] = {"cannot run wasm-validate", "Wasm disagrees", "cannot start TinyCC probe",
                       "cannot start strict Clang probe"};
  /* The compiler runs its tools in a private working directory. */
  char dir[4096], name[4112], search[8192], saved[8192];
  const char suffix[] = "/" ROOT "tools-XXXXXX";
  if (!getcwd(dir, sizeof dir) || strlen(dir) + sizeof suffix > sizeof dir)
    return fail("test tool directory");
  strcat(dir, suffix);
  const char *old = getenv("PATH");
  if (!old || strlen(old) + strlen(dir) + 2 > sizeof search) return fail("test PATH");
  strcpy(saved, old);
  if (!write_file(ROOT "fault.c", "#include <stdio.h>\nint main(void) { puts(\"trap\"); return 0; }\n") ||
      !OK("tcc", "-std=c11", "-Wall", "-Werror", ROOT "fault.c", "-o", ROOT "fault")) return 0;
  if (!mkdtemp(dir)) return fail("cannot create a private tool directory");
  snprintf(search, sizeof search, "%s:%s", dir, saved);
  int ok = 1;
  for (unsigned i = 0; ok && i < sizeof tools / sizeof tools[0]; i++) {
    if (tools[i]) {
      snprintf(name, sizeof name, "%s/%s", dir, tools[i]);
      if (link(ROOT "fault", name)) { ok = 0; break; }
    }
    ok = !setenv("PATH", tools[i] ? search : dir, 1) &&
         CALL(2, codes[i], compiler, "build", source, "--c11", "-o", path) &&
         strstr(err, why[i]) && read_file(path, out, sizeof out) && expected(path, "old\n");
    if (tools[i] && unlink(name)) ok = 0;
  }
  if (setenv("PATH", saved, 1) || rmdir(dir) || !ok) return fail("tool failure or marker check");
  puts("C11: 4 tool failures preserved the old output");
  return 1;
}

static int check_draft(const char *source, const char *entry, const char *wasm, unsigned n) {
  const char *input = ROOT "run.in", *answers = ROOT "run.answers";
  const char header[] = "sim.current.function sim.events.function run.function memory.memory\n";
  char path[96], count[48];
  snprintf(path, sizeof path, ROOT "%s.c", entry);
  snprintf(count, sizeof count, "%u cases\n", n);
  if (!OK(compiler, "build", source, "--run", entry, "-o", path, "--c11") ||
      !OK("build/run-cases", entry, "--c11") || !expected(entry, count) ||
      !run(input, (const char *[]){"node", "test/run-wasm.mjs", wasm, "--sim", NULL}, 0, NULL))
    return 0;
  if (strncmp(out, header, strlen(header))) return fail("unexpected interface for %s", entry);
  if (!compare_rows(wasm, input, answers, n, out + strlen(header)) ||
      !exercise(path, DRIVER, input, answers, n, 0, 1)) return 0;
  printf("C11 %s: %u results, effects and traces agree\n", entry, n);
  return 1;
}

void native_checks(void) {
  if (!bounds() || !laws() || !refusals() || !tool_failures() ||
      !check_draft(DRAFT, "reviewThis", "build/check/review.wasm", 4) ||
      !check_draft("build/check/run-word.lang", "wordPolicy", "build/check/word.wasm", 1188) ||
      !check_draft(DRAFT, "anyDraft", "build/check/draft.wasm", 823)) return;
  const char *extra = ROOT "with space/-extra.c";
  const char *sibling = ROOT "with space/-extra.c.tmp";
  if (mkdir(ROOT "with space", 0700) && errno != EEXIST) {
    fail("cannot prepare output directory");
    return;
  }
  if (!write_file(sibling, "sibling\n") ||
      !OK(compiler, "build", "build/check/run-extra.lang", "--c11", "--run", "anyDraft", "-o", extra) ||
      !OK("cmp", ROOT "anyDraft.c", extra) ||
      !read_file(sibling, out, sizeof out) || !expected("sibling", "sibling\n") ||
      !OK(compiler, "build", "test/native/words.lang", "--c11", "-o", ROOT "bare.c") ||
      !OK("cmp", ROOT "bare.c", ROOT "native-words.calls.c")) return;
  puts("C11: laws, refusals, external symbols and proof erasure passed");
  puts("C11: TinyCC, strict Clang, ASan and UBSan agree with Wasm and evaluator controls");
}
