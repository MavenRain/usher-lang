/* Exercise the public commands. Leave both streams and all inputs under build/check. */
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "commands.h"

extern char **environ;
const char *compiler = "build/langc";
FILE *trace;
char out[524288], err[524288];
unsigned failures;
static unsigned compared, mismatches, evals, lowered, modules, entries;
static int run_only, native_only, component_only;
#define NATIVE "build/check/native/"
#define COMPONENT "build/check/component/"
static const char *scratch = "build/check/";

int fail(const char *format, ...) {
  va_list args;
  va_start(args, format);
  fputs("FAIL ", stderr);
  vfprintf(stderr, format, args);
  fputc('\n', stderr);
  va_end(args);
  failures++;
  return 0;
}

int read_file(const char *path, char *data, size_t cap) {
  FILE *f = fopen(path, "rb");
  if (!f) return fail("cannot open %s", path);
  size_t n = fread(data, 1, cap - 1, f);
  int ok = feof(f) && !ferror(f) && !memchr(data, 0, n);
  data[n] = 0;
  if (fclose(f) || !ok) return fail("bad or truncated text in %s", path);
  return 1;
}

int write_file(const char *path, const char *data) {
  fprintf(trace, "\nfile %s\n%s\n", path, data);
  FILE *f = fopen(path, "wb");
  if (!f) return fail("cannot create %s", path);
  int ok = fputs(data, f) >= 0;
  if (fclose(f) || !ok) return fail("cannot write %s", path);
  return 1;
}

/* Run one command, without a shell. A signal is always a failure. */
int run(const char *input, const char **args, int status, const char *code) {
  posix_spawn_file_actions_t files;
  pid_t child;
  int rc, w;
  /* Keep the four sets of command captures independent. */
  static const char *const captures[][2] = {
    {"build/check/stdout.txt", "build/check/stderr.txt"},
    {"build/check/run-stdout.txt", "build/check/run-stderr.txt"},
    {NATIVE "stdout", NATIVE "stderr"},
    {COMPONENT "stdout", COMPONENT "stderr"}};
  const char *const *capture = captures[component_only ? 3 : native_only ? 2 : run_only ? 1 : 0];
  const char *output = capture[0], *errors = capture[1];
  if (posix_spawn_file_actions_init(&files)) return fail("spawn init");
  rc = posix_spawn_file_actions_addopen(&files, 0, input ? input : "/dev/null", O_RDONLY, 0);
  if (!rc) rc = posix_spawn_file_actions_addopen(&files, 1, output, O_CREAT | O_TRUNC | O_WRONLY, 0600);
  if (!rc) rc = posix_spawn_file_actions_addopen(&files, 2, errors, O_CREAT | O_TRUNC | O_WRONLY, 0600);
  if (!rc) rc = posix_spawnp(&child, args[0], &files, NULL, (char **)args, environ);
  posix_spawn_file_actions_destroy(&files);
  if (rc) return fail("spawn %s, %s", args[0], strerror(rc));
  while (waitpid(child, &w, 0) < 0)
    if (errno != EINTR) return fail("wait for %s", args[0]);
  if (!read_file(output, out, sizeof out) || !read_file(errors, err, sizeof err)) return 0;
  int got = WIFEXITED(w) ? WEXITSTATUS(w) : -1;
  fprintf(trace, "\ncommand");
  for (int i = 0; args[i]; i++) fprintf(trace, " %s", args[i]);
  if (input) fprintf(trace, "\ninput %s", input);
  fprintf(trace, "\nexpected %d %s\nexit %d\nstdout\n%sstderr\n%s", status, code ? code : "", got, out, err);
  char prefix[384] = "";
  if (code && (!strcmp(code, "EVAL_ARGS") || !strcmp(code, "EVAL_ENTRY"))) {
    int name = !strcmp(args[1], "--db") ? (!strcmp(args[3], "--namespace") ? 6 : 4) : 3;
    snprintf(prefix, sizeof prefix, "langc: %s: %s: ", code, args[name]);
  } else if (code) snprintf(prefix, sizeof prefix, "langc: %s: ", code);
  if (got != status || (code && (strncmp(err, prefix, strlen(prefix)) || out[0])) ||
      (status == 0 && err[0])) {
    fprintf(stderr, "command");
    for (int i = 0; args[i]; i++) fprintf(stderr, " %s", args[i]);
    fputc('\n', stderr);
    return fail("expected exit %d %s, got exit %d %.200s %.200s", status, prefix, got, out, err);
  }
  return 1;
}

int expected(const char *what, const char *want) {
  if (strcmp(out, want)) return fail("%s expected '%s', got '%.200s'", what, want, out);
  return 1;
}

static int deep_term(void) {
  FILE *f = fopen("build/check/deep.lang", "w");
  if (!f) return fail("open deep.lang");
  fputs("def deep : Nat := ", f);
  for (int i = 0; i < 1100; i++) fputc('(', f);
  fputc('1', f);
  for (int i = 0; i < 1100; i++) fputc(')', f);
  fputc('\n', f);
  int ok = !ferror(f);
  if (fclose(f) || !ok) return fail("write deep.lang");
  return 1;
}

static int ascii_byte(int c) {
  return (c >= 32 && c <= 126) || c == '\n' || c == '\r' || c == '\t';
}

static int skip_entry(const char *path, const char *name) {
  if (!strcmp(name, ".") || !strcmp(name, "..") || !strcmp(name, ".git") ||
      !strcmp(name, ".DS_Store") || !strcmp(name, "__pycache__")) return 1;
  if (!strcmp(path, ".") &&
      (!strcmp(name, "build") || !strcmp(name, "scratch") ||
       !strncmp(name, ".kanon-", 7))) return 1;
  return !strcmp(path, "./design") && !strcmp(name, "DESIGN.md");
}

static void check_text(const char *path) {
  struct stat st;
  if (lstat(path, &st)) { fail("cannot inspect %s", path); return; }
  if (S_ISDIR(st.st_mode)) {
    DIR *d = opendir(path);
    if (!d) { fail("cannot read %s", path); return; }
    struct dirent *e;
    while ((e = readdir(d))) {
      const char *name = e->d_name;
      char next[512];
      if (skip_entry(path, name)) continue;
      int n = snprintf(next, sizeof next, "%s/%s", path, name);
      if (n < 0 || (size_t)n >= sizeof next) fail("long path under %s", path);
      else check_text(next);
    }
    closedir(d);
    return;
  }
  if (!S_ISREG(st.st_mode)) { fail("expected a source file at %s", path); return; }
  FILE *f = fopen(path, "rb");
  if (!f) { fail("cannot open %s", path); return; }
  int c;
  unsigned line = 1;
  while ((c = fgetc(f)) != EOF) {
    if (!ascii_byte(c)) { fail("non-ASCII text at %s:%u", path, line); break; }
    if (c == '\n') line++;
  }
  if (ferror(f)) fail("read error in %s", path);
  fclose(f);
}

static void review_text(void) {
  unsigned before = failures;
  check_text(".");
  if (OK("shasum", "-a", "256", "design/DESIGN.md"))
    expected("design/DESIGN.md",
             "d12ef517a96dacb46bca0f7fd30de4a41b56f8e4853dbcbd83168af536aa0358  design/DESIGN.md\n");
  if (before == failures) puts("source text: ASCII");
}

int refused_at(const char *path, const char *code, const char *subject) {
  char prefix[224];
  int n = snprintf(prefix, sizeof prefix, "langc: %s: %s: ", code, subject);
  if (n < 0 || (size_t)n >= sizeof prefix) return fail("long diagnostic for %s", path);
  if (strncmp(err, prefix, (size_t)n)) return fail("expected %s in %s, got %s", prefix, path, err);
  return 1;
}

static void refused(const char *dir, unsigned min) {
  char path[512], line[352], file[128], code[96], subject[96], extra;
  unsigned n = 0;
  snprintf(path, sizeof path, "test/%s/expect.txt", dir);
  FILE *f = fopen(path, "r");
  if (!f) { fail("missing %s", path); return; }
  while (fgets(line, sizeof line, f)) {
    int fields = sscanf(line, "%127s %95s %95s %c", file, code, subject, &extra);
    if (fields != 2 && fields != 3) {
      fail("bad refusal in %s, %s", dir, line);
      continue;
    }
    if (!strcmp(file, "deep.lang")) {
      if (!deep_term()) continue;
      snprintf(path, sizeof path, "%s%s", scratch, file);
    } else snprintf(path, sizeof path, "test/%s/%s", dir, file);
    n++;
    if (!CALL(1, code, compiler, "check", path)) continue;
    if (!strcmp(file, "bad-refl.lang") &&
        !strstr(err, "the left side normalizes to 1201, the right side normalizes to 1200"))
      fail("missing normal forms in %s", err);
    if (fields == 3) refused_at(path, code, subject);
    if (store_refusal(path, code) && fields == 3) refused_at(path, code, subject);
    if (!strcmp(dir, "ir") || !strcmp(dir, "safety")) {
      const char *guard = "build/check/unchanged.wasm";
      CALL(1, code, compiler, "ir", path);
      CALL(1, code, compiler, "abi", path);
      if (write_file(guard, "old") && CALL(1, code, compiler, "build", path, "-o", guard) &&
          read_file(guard, out, sizeof out)) expected(path, "old");
    }
  }
  if (ferror(f) || n < min)
    fail("expected at least %u refusals in %s, got %u", min, dir, n);
  fclose(f);
  printf("%s refusals: %u checked\n", dir, n);
}

typedef struct {
  const char *source;
  FILE *calls, *answers;
  unsigned count;
} Grid;

/* Concatenate whole declarations. Keep a separate client for reopen. */
int assemble(const char *path, const char *const *parts) {
  static char text[1048577];
  size_t n = 0;
  for (unsigned i = 0; parts[i]; i++) {
    if (n + 2 >= sizeof text) return fail("%s too large", path);
    if (!read_file(parts[i], text + n, sizeof text - n)) return 0;
    n += strlen(text + n);
    text[n++] = '\n';
  }
  text[n] = 0;
  return write_file(path, text);
}

int terminal_sources(void) {
  const char *library[] = {
    "formers/cells.lang", "terminal/identity.lang", "terminal/history.lang",
    "terminal/discrete.lang", "terminal/set.lang", "terminal/prefix.lang", "terminal/views.lang",
    "terminal/acquisition.lang",
    "terminal/survey.lang", "terminal/resolve.lang", "terminal/read.lang",
    "terminal/budget.lang", "terminal/images.lang", "terminal/occurrence.lang", NULL
  };
  const char *uses[] = {
    "test/terminal/identity.lang", "test/terminal/route.lang", "test/terminal/behaviour.lang",
    "test/terminal/history.lang", "test/terminal/extensions.lang", "test/terminal/tabs.lang",
    "test/terminal/prefix.lang",
    "test/terminal/views.lang", "test/terminal/results.lang", "test/terminal/pixels.lang",
    "test/terminal/samples.lang", "test/terminal/survey.lang", "test/terminal/resolve.lang",
    "test/terminal/reading.lang", "test/terminal/reread.lang", "test/terminal/budget.lang",
    "test/terminal/images.lang", "test/terminal/disagreement.lang", "test/terminal/window.lang",
    "test/terminal/retention.lang", "test/terminal/discrete.lang", "test/terminal/collections.lang",
    "test/terminal/set.lang", "test/terminal/bindings.lang", "test/terminal/occurrence.lang", NULL
  };
  return assemble("build/check/terminal-lib.lang", library) &&
         assemble("build/check/terminal-use.lang", uses);
}

int search_sources(void) {
  const char *interaction[] = {
    "build/check/terminal-lib.lang", "test/cube/hprop.lang",
    "search/act.lang", "search/laws.lang", "search/intent.lang", "search/subsets.lang", NULL
  };
  const char *vectors[] = {
    "search/bounds.lang", "search/listed.lang", "search/vectors.lang", "search/signals.lang", NULL
  };
  const char *library[] = {
    "build/check/interaction-base.lang", "search/verdict.lang", "search/claims.lang",
    "search/ask.lang", "search/evidence.lang", "search/query.lang",
    "search/provider.lang", "search/recording.lang", "search/conditions.lang",
    "search/orders.lang", "search/gather.lang", "search/archives.lang", "search/frozen.lang", NULL
  };
  const char *fixtures[] = {
    "test/terminal/identity.lang", "test/terminal/route.lang", "test/terminal/history.lang",
    "test/terminal/tabs.lang", "test/terminal/pixels.lang", "test/terminal/samples.lang",
    "test/terminal/survey.lang", "test/terminal/resolve.lang", "test/terminal/reading.lang",
    "test/terminal/budget.lang", "test/terminal/disagreement.lang",
    "test/search/act.lang", "test/search/verdict.lang",
    "test/search/claims.lang", "test/search/privacy.lang", "test/search/evidence.lang",
    "test/search/query.lang", "test/search/recording.lang", "test/search/conditions.lang", NULL
  };
  const char *uses[] = {
    "build/check/search-fixtures.lang", "test/search/binders.lang",
    "test/search/visibility.lang", "test/search/private-literal.lang",
    "test/search/replay.lang", "test/search/no-dispatch.lang", "test/search/literal.lang",
    "test/search/provider.lang", "test/search/gather.lang", "test/search/plan.lang",
    "test/search/round.lang", "test/search/interleave.lang", "test/search/archives.lang",
    "test/search/frozen.lang", "test/search/coverage.lang", NULL
  };
  const char *finite[] = {
    "build/check/search-lib.lang", "build/check/vector-base.lang",
    "search/profiles.lang", "search/closure.lang",
    "search/rows.lang", "search/domain.lang", "search/certified.lang", "search/range.lang", NULL
  };
  const char *profiles[] = {
    "build/check/search-fixtures.lang", "test/finite/bounds.lang", "test/finite/listed.lang",
    "test/finite/signals.lang", "test/finite/vectors.lang", "test/finite/profiles.lang",
    "test/finite/finite.lang", "test/finite/closure.lang", "test/finite/rows.lang",
    "test/finite/domain.lang", "test/finite/triple.lang", "test/finite/certified.lang",
    "test/finite/range.lang", NULL
  };
  const char *moves[] = {
    "search/extensions.lang", "search/tables.lang",
    "search/composition.lang", "search/words.lang", "search/endpoints.lang",
    "search/execution.lang", "search/truth.lang", "search/probes.lang", NULL
  };
  const char *calls[] = {
    "build/check/interaction-base.lang", "build/check/vector-base.lang",
    "build/check/moves.lang", NULL
  };
  const char *complete[] = {"build/check/finite-lib.lang", "build/check/moves.lang", NULL};
  const char *traces[] = {
    "test/terminal/identity.lang", "test/terminal/route.lang", "test/terminal/behaviour.lang",
    "test/terminal/history.lang", "test/terminal/views.lang", "test/search/act.lang",
    "test/finite/listed.lang", "test/finite/triple.lang",
    "test/calls/extensions.lang", "test/calls/tables.lang",
    "test/calls/composition.lang", "test/calls/words.lang", "test/calls/endpoints.lang",
    "test/calls/execution.lang", "test/calls/wide.lang", "test/calls/truth.lang",
    "test/calls/probes.lang", "test/calls/counting.lang", NULL
  };
  return terminal_sources() &&
         assemble("build/check/interaction-base.lang", interaction) &&
         assemble("build/check/vector-base.lang", vectors) &&
         assemble("build/check/search-lib.lang", library) &&
         assemble("build/check/search-fixtures.lang", fixtures) &&
         assemble("build/check/search-use.lang", uses) &&
         assemble("build/check/finite-lib.lang", finite) &&
         assemble("build/check/finite-use.lang", profiles) &&
         assemble("build/check/moves.lang", moves) &&
         assemble("build/check/search-all.lang", complete) &&
         assemble("build/check/calls-lib.lang", calls) &&
         assemble("build/check/calls-use.lang", traces);
}

/* The clients use the S6 definitions they need. Also check all
   libraries together, with the same source order as the S6 gate. */
int embedding_sources(void) {
  const char *body[] = {
    "embedding/space.lang", "embedding/vectors.lang", "embedding/chunks.lang",
    "embedding/encode.lang", "embedding/records.lang", "embedding/best.lang",
    "embedding/index.lang", "embedding/rank.lang", "embedding/boards.lang", NULL
  };
  const char *all[] = {
    "build/check/search-all.lang", "build/check/embedding-base.lang",
    "embedding/maximum.lang", "embedding/archives.lang", "embedding/images.lang",
    "embedding/slots.lang", NULL
  };
  const char *library[] = {"build/check/finite-lib.lang", "build/check/embedding-base.lang", NULL};
  const char *summary[] = {
    "build/check/finite-lib.lang", "search/extensions.lang", "search/truth.lang",
    "search/probes.lang", "build/check/embedding-base.lang",
    "embedding/maximum.lang", "embedding/images.lang", NULL
  };
  const char *fixtures[] = {
    "build/check/search-fixtures.lang", "test/embedding/vectors.lang",
    "test/embedding/rounding.lang", "test/embedding/encode.lang",
    "test/embedding/privacy.lang", "test/embedding/best.lang",
    "test/embedding/index.lang", "test/embedding/rank.lang", "test/embedding/catalog.lang", NULL
  };
  const char *examples[] = {
    "build/check/embedding-fixtures.lang", "test/embedding/checks.lang",
    "test/embedding/parallel.lang", NULL
  };
  const char *proofs[] = {
    "build/check/embedding-fixtures.lang", "test/summary/image.lang", NULL
  };
  const char *slots[] = {
    "build/check/embedding-lib.lang", "embedding/maximum.lang",
    "embedding/slots.lang", "embedding/archives.lang", NULL
  };
  const char *table[] = {
    "build/check/embedding-fixtures.lang", "test/slots/slots.lang",
    "test/slots/occurrence.lang", "test/slots/context.lang", "test/slots/archives.lang", NULL
  };
  return search_sources() &&
         assemble("build/check/embedding-base.lang", body) &&
         assemble("build/check/embedding-all.lang", all) &&
         assemble("build/check/embedding-lib.lang", library) &&
         assemble("build/check/summary-lib.lang", summary) &&
         assemble("build/check/embedding-fixtures.lang", fixtures) &&
         assemble("build/check/embedding-use.lang", examples) &&
         assemble("build/check/summary-use.lang", proofs) &&
         assemble("build/check/slots-lib.lang", slots) &&
         assemble("build/check/slots-use.lang", table);
}

/* Each client sees the same checked definitions. Keep the complete
   input and check the subject of each refusal on both paths. */
static void proof_suite(const char *name, const char *stem, const char *lib,
                        const char *use, unsigned min) {
  static char source[1048577];
  const char *parts[] = {lib, use, NULL};
  char client[128], path[256], test[256], row[320], file[128], code[64], subject[96], extra;
  char seen[256][128];
  unsigned n = 0;
  snprintf(client, sizeof client, "build/check/%s.lang", name);
  if (!OK(compiler, "check", lib) || !expected(lib, "ok\n") ||
      !assemble(client, parts) || !read_file(client, source, sizeof source) ||
      !OK(compiler, "check", client) ||
      !expected(client, "ok\n") || !OK(compiler, "abi", client) || !expected(client, "") ||
      !OK(compiler, "ir", client) || !expected(client, "") || !store_program(client, 1)) return;
  size_t end = strlen(source);
  if (end + 2 >= sizeof source) { fail("%s client too large", name); return; }
  snprintf(path, sizeof path, "test/%s/expect.txt", name);
  FILE *f = fopen(path, "r");
  if (!f) { fail("missing %s refusal list", name); return; }
  while (fgets(row, sizeof row, f)) {
    if (sscanf(row, "%127s %63s %95s %c", file, code, subject, &extra) != 3 ||
        strchr(file, '/') || n == sizeof seen / sizeof seen[0]) {
      fail("bad %s refusal %s", name, row);
      continue;
    }
    for (unsigned i = 0; i < n; i++)
      if (!strcmp(seen[i], file)) fail("duplicate %s refusal %s", name, file);
    snprintf(path, sizeof path, "test/%s/%s", name, file);
    snprintf(test, sizeof test, "build/check/%s-%s", stem, file);
    if (!read_file(path, source + end, sizeof source - end) || !write_file(test, source) ||
        !CALL(1, code, compiler, "check", test) || !refused_at(test, code, subject) ||
        !store_refusal(test, code) || !refused_at(test, code, subject)) continue;
    strcpy(seen[n++], file);
  }
  if (ferror(f) || n < min) fail("missing %s refusals, got %u", name, n);
  if (fclose(f)) fail("close %s refusal list", name);
  printf("%s: library and client checked, %u refusals\n", name, n);
}

static void cells(void) {
  proof_suite("cells", "cell", "formers/cells.lang", "test/cells/use.lang", 33);
}

static void terminal(void) {
  if (terminal_sources())
    proof_suite("terminal", "terminal", "build/check/terminal-lib.lang",
                "build/check/terminal-use.lang", 72);
}

static void search(void) {
  if (!search_sources() || !OK(compiler, "check", "build/check/search-all.lang") ||
      !expected("build/check/search-all.lang", "ok\n")) return;
  proof_suite("search", "search", "build/check/search-lib.lang",
              "build/check/search-use.lang", 72);
  proof_suite("finite", "finite", "build/check/finite-lib.lang",
              "build/check/finite-use.lang", 24);
  proof_suite("calls", "calls", "build/check/calls-lib.lang",
              "build/check/calls-use.lang", 24);
}

static void embedding(void) {
  if (!embedding_sources() || !OK(compiler, "check", "build/check/embedding-all.lang") ||
      !expected("build/check/embedding-all.lang", "ok\n")) return;
  proof_suite("embedding", "embedding", "build/check/embedding-lib.lang",
              "build/check/embedding-use.lang", 76);
  proof_suite("summary", "summary", "build/check/summary-lib.lang",
              "build/check/summary-use.lang", 8);
  proof_suite("slots", "slots", "build/check/slots-lib.lang",
              "build/check/slots-use.lang", 10);
}

static int authority_client(void) {
  const char *client[] = {
    "test/terminal/identity.lang", "test/terminal/route.lang", "test/terminal/history.lang",
    "test/authority/names.lang", "test/authority/ticket.lang", "test/authority/guard.lang",
    "test/authority/provider.lang",
    "test/authority/gate.lang", "test/authority/literal.lang", "test/authority/attempt.lang", NULL
  };
  return assemble("build/check/authority-use.lang", client);
}

static void authority(void) {
  const char *library[] = {
    "build/check/terminal-lib.lang", "authority/ticket.lang", "authority/guard.lang",
    "authority/gate.lang", "authority/literal.lang", NULL
  };
  if (terminal_sources() && assemble("build/check/authority-lib.lang", library) &&
      authority_client())
    proof_suite("authority", "authority", "build/check/authority-lib.lang",
                "build/check/authority-use.lang", 63);
}

static void delivery(void) {
  const char *library[] = {
    "build/check/search-lib.lang", "search/extensions.lang",
    "authority/ticket.lang", "authority/guard.lang", "authority/gate.lang",
    "authority/literal.lang", "delivery/motion.lang", "delivery/issue.lang",
    "delivery/trace.lang", "delivery/passage.lang", "delivery/account.lang",
    "delivery/post.lang", "delivery/completed.lang", "delivery/inspection.lang",
    "delivery/decision.lang", "delivery/attempt.lang", "delivery/caller.lang",
    "delivery/sequence.lang", NULL
  };
  const char *client[] = {
    "build/check/authority-use.lang", "test/terminal/pixels.lang", "test/terminal/samples.lang",
    "test/delivery/motion.lang", "test/delivery/moves.lang", "test/delivery/visibility.lang",
    "test/delivery/trace-laws.lang", "test/delivery/attempt-laws.lang", "test/delivery/post.lang",
    "test/delivery/review-laws.lang", "test/delivery/caller-laws.lang",
    "test/delivery/outcome-laws.lang", "test/delivery/passages.lang", "test/delivery/outcomes.lang",
    "test/delivery/inspection.lang", "test/delivery/audit.lang", "test/delivery/clients.lang",
    "test/delivery/sequence.lang", "test/delivery/loss.lang",
    "test/delivery/debit-laws.lang", "test/delivery/charged.lang", NULL
  };
  if (search_sources() && authority_client() &&
      assemble("build/check/delivery-lib.lang", library) &&
      assemble("build/check/delivery-use.lang", client))
    proof_suite("delivery", "delivery", "build/check/delivery-lib.lang",
                "build/check/delivery-use.lang", 76);
}

static int reader_sources(void) {
  /* Use the checked Reading and its prerequisites. */
  const char *library[] = {
    "build/check/search-lib.lang", "search/extensions.lang",
    "authority/ticket.lang", "authority/guard.lang", "authority/gate.lang",
    "authority/literal.lang", "delivery/motion.lang", "delivery/issue.lang",
    "delivery/trace.lang", "delivery/passage.lang", "delivery/post.lang",
    "delivery/inspection.lang", "reader/exchange.lang", "reader/agreement.lang",
    "reader/originals.lang", "reader/prompts.lang", "reader/compare.lang", NULL
  };
  const char *client[] = {
    "test/terminal/identity.lang", "test/terminal/route.lang", "test/terminal/history.lang",
    "test/terminal/pixels.lang", "test/terminal/samples.lang", "test/terminal/budget.lang",
    "test/reader/square.lang", "test/reader/agreement.lang", "test/reader/records.lang",
    "test/reader/inputs.lang", "test/reader/contexts.lang", "test/reader/projections.lang",
    "test/reader/limits.lang", "test/reader/consumers.lang", "test/reader/consequences.lang", NULL
  };
  return search_sources() && assemble("build/check/reader-lib.lang", library) &&
         assemble("build/check/reader-use.lang", client);
}

static void reader(void) {
  if (reader_sources())
    proof_suite("reader", "reader", "build/check/reader-lib.lang",
                "build/check/reader-use.lang", 59);
}

/* Each client starts from the checked simulator. Keep the large
   record and completion proofs out of the worked example. */
int protocol_sources(void) {
  const char *base[] = {
    "build/check/search-lib.lang", "search/extensions.lang",
    "authority/ticket.lang", "authority/guard.lang", "authority/gate.lang",
    "authority/literal.lang", "delivery/motion.lang", "delivery/issue.lang",
    "delivery/trace.lang", "delivery/passage.lang", "delivery/post.lang",
    "delivery/inspection.lang", "delivery/account.lang", NULL
  };
  const char *protocol[] = {
    "build/check/protocol-base.lang", "delivery/decision.lang", "delivery/attempt.lang",
    "build/check/vector-base.lang", "search/profiles.lang", "search/closure.lang",
    "search/range.lang", "search/truth.lang",
    "protocol/range.lang", "protocol/checks.lang", "protocol/verdict.lang",
    "protocol/windows.lang", "protocol/issued.lang", "protocol/counts.lang",
    "protocol/traces.lang", "protocol/audit.lang", "protocol/meaning.lang",
    "protocol/links.lang", NULL
  };
  const char *checks[] = {
    "build/check/authority-use.lang", "test/delivery/passages.lang",
    "test/delivery/outcomes.lang", "test/finite/listed.lang",
    "test/protocol/window.lang", "test/protocol/gates.lang", "test/protocol/actual.lang",
    "test/protocol/audit.lang", "test/protocol/streams.lang", "test/protocol/meaning.lang",
    "test/protocol/live.lang", NULL
  };
  const char *observations[] = {
    "build/check/reader-lib.lang", "delivery/account.lang", "delivery/decision.lang",
    "delivery/attempt.lang", "worked/inspect.lang", "worked/current.lang", "worked/there.lang",
    "build/check/vector-base.lang", "search/profiles.lang", "search/closure.lang",
    "search/range.lang", "observations/selection.lang", "observations/readers.lang",
    "observations/steps.lang", NULL
  };
  const char *views[] = {
    "test/terminal/identity.lang", "test/terminal/route.lang", "test/terminal/history.lang",
    "test/terminal/pixels.lang", "test/terminal/samples.lang", "test/terminal/budget.lang",
    "test/reader/records.lang", "test/reader/inputs.lang", "test/finite/listed.lang",
    "test/observations/read.lang", "test/observations/facts.lang",
    "test/observations/choices.lang", "test/observations/panels.lang",
    "test/observations/slots.lang", NULL
  };
  const char *recordings[] = {
    "build/check/reader-lib.lang", "delivery/account.lang", "delivery/completed.lang",
    "delivery/decision.lang", "delivery/attempt.lang", "delivery/caller.lang",
    "worked/inspect.lang", "worked/current.lang", "worked/there.lang",
    "recordings/file.lang", "recordings/records.lang", "recordings/questions.lang",
    "recordings/consume.lang", "recordings/evidence.lang", "recordings/schedule.lang", NULL
  };
  const char *sessions[] = {
    "build/check/authority-use.lang", "test/delivery/passages.lang",
    "test/delivery/outcomes.lang", "test/recordings/losses.lang",
    "test/recordings/session.lang", "test/recordings/resumption.lang",
    "test/recordings/gaps.lang", "test/terminal/prefix.lang",
    "test/recordings/trip.lang", "test/recordings/notices-at-cut.lang", NULL
  };
  const char *runs[] = {
    "build/check/vector-base.lang", "search/truth.lang", "search/probes.lang",
    "recordings/runs.lang", NULL
  };
  const char *passages[] = {
    "test/terminal/identity.lang", "test/terminal/route.lang", "test/terminal/history.lang",
    "test/authority/names.lang", "test/authority/ticket.lang", "test/authority/literal.lang",
    "test/delivery/passages.lang", NULL
  };
  const char *completions[] = {
    "build/check/protocol-base.lang", "delivery/decision.lang", "delivery/attempt.lang",
    "worked/current.lang", "worked/there.lang", "build/check/runs-base.lang",
    "recordings/here.lang", NULL
  };
  const char *choices[] = {
    "build/check/run-cuts.lang", "test/finite/listed.lang", "test/completions/completed.lang",
    "test/completions/probes.lang", "test/completions/profiles.lang", NULL
  };
  const char *providers[] = {
    "build/check/protocol-base.lang", "delivery/completed.lang", "delivery/decision.lang",
    "delivery/attempt.lang", "delivery/caller.lang", "build/check/runs-base.lang",
    "recordings/providers.lang", NULL
  };
  const char *answers[] = {
    "build/check/run-cuts.lang", "test/providers/sides.lang", "test/providers/views.lang",
    "test/providers/reveal.lang", NULL
  };
  return reader_sources() && authority_client() &&
    assemble("build/check/protocol-base.lang", base) &&
    assemble("build/check/protocol-lib.lang", protocol) &&
    assemble("build/check/protocol-use.lang", checks) &&
    assemble("build/check/observations-lib.lang", observations) &&
    assemble("build/check/observations-use.lang", views) &&
    assemble("build/check/recordings-lib.lang", recordings) &&
    assemble("build/check/recordings-use.lang", sessions) &&
    assemble("build/check/runs-base.lang", runs) &&
    assemble("build/check/run-cuts.lang", passages) &&
    assemble("build/check/completions-lib.lang", completions) &&
    assemble("build/check/completions-use.lang", choices) &&
    assemble("build/check/providers-lib.lang", providers) &&
    assemble("build/check/providers-use.lang", answers);
}

static void protocol(void) {
  if (!protocol_sources()) return;
  proof_suite("protocol", "protocol", "build/check/protocol-lib.lang",
              "build/check/protocol-use.lang", 24);
  proof_suite("observations", "observations", "build/check/observations-lib.lang",
              "build/check/observations-use.lang", 14);
  proof_suite("recordings", "recordings", "build/check/recordings-lib.lang",
              "build/check/recordings-use.lang", 18);
  proof_suite("completions", "completions", "build/check/completions-lib.lang",
              "build/check/completions-use.lang", 4);
  proof_suite("providers", "providers", "build/check/providers-lib.lang",
              "build/check/providers-use.lang", 3);
}

/* Check one client from survey through readback. Use only the
   needed S6 sources. Composition and the gate both define together. */
static int worked_sources(int fixtures) {
  const char *library[] = {
    "build/check/terminal-lib.lang", "test/cube/hprop.lang",
    "search/act.lang", "search/subsets.lang", "search/verdict.lang",
    "search/claims.lang", "search/ask.lang", "search/evidence.lang",
    "search/query.lang", "search/provider.lang", "search/recording.lang",
    "search/conditions.lang", "search/orders.lang", "search/gather.lang",
    "search/frozen.lang", "search/extensions.lang",
    "authority/ticket.lang", "authority/guard.lang", "authority/gate.lang",
    "authority/literal.lang", "delivery/motion.lang", "delivery/issue.lang",
    "delivery/trace.lang", "delivery/passage.lang", "delivery/post.lang",
    "delivery/inspection.lang", "reader/exchange.lang", "reader/agreement.lang",
    "reader/originals.lang", "reader/prompts.lang", "reader/compare.lang",
    "delivery/account.lang", "delivery/decision.lang", "delivery/attempt.lang",
    "build/check/vector-base.lang", "search/profiles.lang", "search/rows.lang",
    "search/domain.lang", "build/check/embedding-base.lang",
    "worked/inspect.lang", "worked/current.lang", "worked/there.lang", NULL
  };
  const char *client[] = {
    "test/terminal/identity.lang", "test/terminal/route.lang",
    "test/terminal/pixels.lang", "test/terminal/samples.lang",
    "test/worked/words.lang", "test/worked/vectors.lang", "test/worked/score-law.lang",
    "test/worked/survey.lang", "test/worked/collect.lang", "test/worked/recordings.lang",
    "test/worked/rank.lang", "test/worked/locate.lang", "test/worked/citations.lang",
    "test/worked/steps.lang", "test/worked/scenes.lang", "test/worked/show.lang",
    "test/worked/viewports.lang", "test/worked/review-law.lang", "test/worked/questions.lang",
    "test/worked/readings.lang", "test/worked/inspect.lang", "test/worked/transport.lang",
    "test/worked/current-law.lang", "test/worked/draft.lang", "test/worked/click.lang",
    "test/worked/draft-law.lang", "test/worked/interference.lang", "test/worked/audit.lang",
    /* The run client uses all histories and the audit, then adds
       its own comparisons. Check the rest in the worked suite. */
    fixtures ? NULL : "test/worked/events.lang", "test/worked/readback.lang", "test/worked/delivery.lang",
    "test/worked/uncertain.lang", "test/worked/review.lang", "test/worked/complete.lang", NULL
  };
  return embedding_sources() && assemble("build/check/worked-lib.lang", library) &&
         assemble(fixtures ? "build/check/run-history.lang" : "build/check/worked-use.lang", client);
}

static void worked(void) {
  if (worked_sources(0))
    proof_suite("worked", "worked", "build/check/worked-lib.lang",
                "build/check/worked-use.lang", 41);
}

static void executable(void) {
  if (!worked_sources(1) || !run_sources()) return;
  proof_suite("run", "run", "build/check/run-lib.lang", "build/check/run-use.lang", 8);
  if (!failures) run_modules();
}

static int scalar(const char *s) {
  size_t n = strspn(s, "0123456789");
  return n && n <= 20 && !strcmp(s + n, "\n") &&
         (n < 20 || strncmp(s, "18446744073709551615", 20) <= 0);
}

static int evaluate(Grid *g, const char *call, const char *want, int compare) {
  char copy[512], *save = NULL;
  const char *args[21] = {compiler, "eval", g->source};
  unsigned n = 3;
  if (strlen(call) >= sizeof copy) return fail("long input %s", call);
  strcpy(copy, call);
  for (char *a = strtok_r(copy, " ", &save); a; a = strtok_r(NULL, " ", &save)) {
    if (n >= 20) return fail("too many arguments in %s", call);
    args[n++] = a;
  }
  if (!run(NULL, args, 0, NULL)) return 0;
  if (want) {
    evals++;
    if (!expected(call, want)) return 0;
    if (!native_only) store_eval(args + 3, want);
  }
  if (!compare) return 1;
  if (!scalar(out)) return fail("%s %s returned %s", g->source, call, out);
  fprintf(g->calls, "%s\n", call);
  fputs(out, g->answers);
  g->count++;
  return 1;
}

/* A full Cartesian product, including values around both word boundaries. */
static int grid(Grid *g, char *sig) {
  static const char *numbers[] = {"0", "1", "2", "3", "5", "7", "4294967295",
                                  "4294967296", "4294967297", "18446744073709551615"};
  char *begin = strstr(sig, " ("), *end = strchr(sig, ')'), *save = NULL;
  unsigned width[16], argc = 0, total = 1;
  if (!begin || !end || begin + 2 > end) return fail("invalid IR %s", sig);
  *begin = *end = 0;
  for (char *t = strtok_r(begin + 2, ", ", &save); t; t = strtok_r(NULL, ", ", &save)) {
    if (argc >= 16 || (strcmp(t, "flag") && strcmp(t, "nat"))) return fail("IR argument %s", t);
    width[argc] = !strcmp(t, "flag") ? 2 : 10;
    total *= width[argc++];
    if (total > 10000) return fail("test grid too large for %s", sig);
  }
  for (unsigned i = 0; i < total; i++) {
    char call[512];
    if (strlen(sig) >= sizeof call) return fail("long entry name");
    strcpy(call, sig);
    unsigned k = total;
    for (unsigned j = 0; j < argc; j++) {
      k /= width[j];
      const char *a = numbers[i / k % width[j]];
      if (strlen(call) + strlen(a) + 2 > sizeof call) return fail("long grid input");
      strcat(call, " ");
      strcat(call, a);
    }
    if (!evaluate(g, call, NULL, 1)) return 0;
  }
  return 1;
}

static int exported(const char *abi, const char *call) {
  size_t n = strcspn(call, " ");
  while (*abi) {
    size_t m = strcspn(abi, "\n");
    if (n == m && !strncmp(abi, call, n)) return 1;
    abi += m;
    if (*abi) abi++;
  }
  return 0;
}

static unsigned fixtures;

static void examples(Grid *g, const char *name, const char *path, const char *abi) {
  char line[1024];
  FILE *f = fopen(path, "r");
  if (!f) { fail("open %s", path); return; }
  while (fgets(line, sizeof line, f)) {
    char *call = strchr(line, ' '), *want = strstr(line, " => ");
    if (!call || !want || want <= call || !strchr(want, '\n')) {
      fail("bad input in %s, %s", path, line);
      continue;
    }
    *call++ = *want = 0;
    if (strcmp(line, name)) continue;
    int entry = exported(abi, call);
    if ((!strcmp(name, "entries") || !strcmp(path, "test/safety/calls.txt")) && !entry)
      fail("missing entry %s in %s", call, g->source);
    fixtures++;
    evaluate(g, call, want + 4, entry);
  }
  if (ferror(f)) fail("read %s", path);
  fclose(f);
}

static void compare(Grid *g, const char *calls, const char *answers, const char *wasm) {
  const char *args[] = {"node", "test/run-wasm.mjs", wasm, "-", NULL};
  if (!run(calls, args, 0, NULL)) return;
  FILE *f = fopen(answers, "r"), *inputs = fopen(calls, "r");
  if (f && inputs) {
    char want[128], call[512], *p = out;
    for (unsigned i = 0; i < g->count; i++) {
      if (!fgets(want, sizeof want, f) || !fgets(call, sizeof call, inputs)) {
        fail("missing comparison data for %s", wasm);
        break;
      }
      char *end = strchr(p, '\n');
      if (!end) { fail("missing answer for %s %s", wasm, call); break; }
      call[strcspn(call, "\n")] = 0;
      char next = end[1];
      end[1] = 0;
      compared++;
      if (!scalar(want) || !scalar(p) || strcmp(want, p)) {
        mismatches++;
        fail("%s %s, evaluator %sWasm %s", wasm, call, want, p);
      }
      end[1] = next;
      p = end + 1;
    }
    if (*p || fgetc(f) != EOF || fgetc(inputs) != EOF || ferror(f) || ferror(inputs))
      fail("extra data or read error for %s", wasm);
  } else fail("open comparisons for %s", wasm);
  if (f) fclose(f);
  if (inputs) fclose(inputs);
}

static int unsafe_wasm_op(const char *dump) {
  const char *p = dump;
  while (*p) {
    const char *eol = strchr(p, '\n');
    size_t len = eol ? (size_t)(eol - p) : strlen(p);
    const char *bar = strstr(p, "| ");
    if (bar && bar < p + len) {
      const char *op = bar + 2;
      char tok[64];
      size_t n = 0;
      while (op < p + len && *op == ' ') op++;
      while (op + n < p + len && op[n] != ' ' && op[n] != '\t' && op[n] != '\r' && n + 1 < sizeof tok)
        tok[n] = op[n], n++;
      tok[n] = 0;
      if (!strcmp(tok, "loop") || !strcmp(tok, "unreachable") ||
          !strcmp(tok, "memory.grow") || !strcmp(tok, "memory.size") ||
          !strcmp(tok, "call") || !strcmp(tok, "call_indirect") ||
          !strcmp(tok, "br_table") || strstr(tok, ".load") || strstr(tok, ".store"))
        return 1;
    }
    p = eol ? eol + 1 : p + len;
  }
  return 0;
}

typedef enum { FULL_GRID, NATIVE_WORDS } Examples;

static void module(const char *prefix, const char *source, const char *name,
                   const char *tests, Examples mode) {
  static char abi[sizeof out], ir[sizeof out];
  char wasm[256], calls[256], answers[256];
  snprintf(wasm, sizeof wasm, "%s%s-%s.wasm", scratch, prefix, name);
  snprintf(calls, sizeof calls, "%s%s-%s.calls", scratch, prefix, name);
  snprintf(answers, sizeof answers, "%s%s-%s.answers", scratch, prefix, name);
  if (!OK(compiler, "abi", source)) return;
  strcpy(abi, out);
  if (!OK(compiler, "ir", source)) return;
  strcpy(ir, out);
  if (unlink(wasm) && errno != ENOENT) { fail("cannot remove %s", wasm); return; }
  if (!OK(compiler, "build", source, "-o", wasm) || !OK("wasm-validate", wasm) ||
      !OK("wasm-objdump", "-x", wasm) || !OK("wasm-objdump", "-d", wasm)) return;
  if (unsafe_wasm_op(out))
    fail("unsafe instruction in %s", wasm);
  modules++;
  Grid g = {source, fopen(calls, "w"), fopen(answers, "w"), 0};
  if (g.calls && g.answers) {
    char *save = NULL, *entry = abi;
    for (char *line = strtok_r(ir, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
      if (strncmp(line, "func ", 5)) continue;
      size_t n = strcspn(entry, "\n");
      if (!n || !entry[n] || strncmp(line + 5, entry, n) || line[5 + n] != ' ') {
        fail("ABI and IR disagree in %s, %s", source, line);
        break;
      }
      entry += n + 1;
      entries++;
      if (mode == FULL_GRID) grid(&g, line + 5);
    }
    if (*entry) fail("missing IR for %s in %s", entry, source);
    lowered++;
    examples(&g, name, tests, abi);
    if (mode == NATIVE_WORDS) {
      /* eval takes typed flags. Both raw ABIs return zero instead. */
      const char *bad[] = {"2", "18446744073709551615"};
      for (unsigned i = 0; i < 2; i++) {
        if (!CALL(2, "EVAL_ARGS", compiler, "eval", source, "simGate", bad[i])) break;
        fprintf(g.calls, "simGate %s\n", bad[i]);
        fputs("0\n", g.answers);
        g.count++;
      }
    }
  } else fail("cannot open test files for %s", source);
  int ok = g.calls && !ferror(g.calls) && g.answers && !ferror(g.answers);
  if (g.calls && fclose(g.calls)) ok = 0;
  if (g.answers && fclose(g.answers)) ok = 0;
  if (!ok) { fail("saving test calls for %s", source); return; }
  compare(&g, calls, answers, wasm);
  if (native_only) native_scalar(source, abi, calls, answers, g.count);
  printf("  %s: %u comparisons\n", source, g.count);
}

static void suite(const char *root, const char *tests, unsigned min) {
  static char negative[32768];
  char path[512], name[128], line[1024];
  unsigned count = 0;
  negative[0] = 0;
  if (strcmp(root, "examples")) {
    snprintf(path, sizeof path, "%s/expect.txt", root);
    if (!read_file(path, negative, sizeof negative)) return;
  }
  DIR *d = opendir(root);
  if (!d) { fail("cannot open %s", root); return; }
  struct dirent *e;
  fixtures = 0;
  while ((e = readdir(d))) {
    const char *file = e->d_name;
    size_t n = strlen(file);
    if (n <= 5 || strcmp(file + n - 5, ".lang")) continue;
    if (n >= sizeof name) { fail("long file name %s", file); continue; }
    int skip = 0;
    for (char *p = negative; p && *p; ) {
      if (!strncmp(p, file, n) && p[n] == ' ') skip = 1;
      p = strchr(p, '\n');
      if (p) p++;
    }
    if (skip) continue;
    snprintf(path, sizeof path, "%s/%s", root, file);
    strcpy(name, file);
    name[n - 5] = 0;
    if (!OK(compiler, "check", path) || !expected(path, "ok\n")) continue;
    count++;
    if (!native_only) store_program(path, !tests);
    if (tests) {
      const char *slash = strrchr(root, '/');
      module(slash ? slash + 1 : root, path, name, tests, FULL_GRID);
    } else {
      if (OK(compiler, "abi", path)) expected(path, "");
      if (OK(compiler, "ir", path)) expected(path, "");
    }
  }
  closedir(d);
  if (count < min) fail("expected at least %u positive %s inputs, got %u", min, root, count);
  printf("%s: %u checked\n", root, count);
  if (!tests) return;
  FILE *f = fopen(tests, "r");
  if (!f) { fail("cannot open %s", tests); return; }
  unsigned rows = 0;
  while (fgets(line, sizeof line, f)) rows++;
  if (ferror(f) || !rows || rows != fixtures)
    fail("%s expected %u evaluations, got %u", tests, rows, fixtures);
  fclose(f);
}

/* Exercise the cutoffs with compact generated terms. Keep the inputs. */
static void limits(void) {
  const char *files[] = {"dimension-limit", "clause-limit", "proof-depth", "tube-limit",
                         "expanded", "exports", "source-size", "last-slot", "last-clause"};
  unsigned before = failures;
  for (unsigned k = 0; k < sizeof files / sizeof files[0]; k++) {
    char path[256];
    snprintf(path, sizeof path, "%s%s.lang", scratch, files[k]);
    FILE *f = fopen(path, "w");
    if (!f) { fail("open %s", path); return; }
    if (k == 0 || k == 1 || k >= 7) {
      int pairs = k == 1 || k == 8;
      int count = k == 0 ? 33 : k == 1 ? 16 : k == 7 ? 32 : 14;
      fputs("def law : Proof ((", f);
      for (int i = 0; i < count; i++) fprintf(f, "d%d ", i);
      fputs(": Dim) -> DimEq ", f);
      for (int side = 0; side < 2; side++) {
        if (side) fputs(" (swap (swap ", f);
        int n = pairs ? count / 2 : count;
        for (int i = 0; i < n; i++) {
          if (i + 1 < n) fputs("(meet ", f);
          if (pairs) fprintf(f, "(join d%d d%d) ", 2*i, 2*i+1);
          else fprintf(f, "d%d ", i);
        }
        for (int i = 1; i < n; i++) fputc(')', f);
        if (side) fputs("))", f);
      }
      fputs(") := fun ", f);
      for (int i = 0; i < count; i++) fprintf(f, "d%d ", i);
      fputs("=> same\n", f);
    } else if (k == 2) {
      fputs("def deep : Proof (Dim) := ", f);
      for (int i = 0; i < 270; i++) fputs("(swap ", f);
      fputs("one", f);
      for (int i = 0; i < 270; i++) fputc(')', f);
      fputc('\n', f);
    } else if (k == 3) {
      fputs("def box : Proof (Unit) := hcomp Unit unit ", f);
      for (int i = 0; i < 33; i++) fputs("(tube top (fun i => unit) ", f);
      fputs("closed", f);
      for (int i = 0; i < 33; i++) fputc(')', f);
      fputc('\n', f);
    } else if (k == 4) {
      fputs("def share : Nat -> Nat := fun n => natSub n n\n"
            "def expanded : Nat -> Nat := fun n => ", f);
      for (int i = 0; i < 12; i++) fputs("(share ", f);
      fputs("n))))))))))))\n", f);
    } else if (k == 5) {
      for (int i = 0; i < 1025; i++) fprintf(f, "def n%d : Nat := 0\n", i);
    } else {
      for (int i = 0; i <= 1048576; i++) fputc(' ', f);
    }
    int ok = !ferror(f);
    if (fclose(f) || !ok) { fail("write %s", path); return; }
    if (k < 4) CALL(1, "CUBE_LIMIT", compiler, "check", path);
    else if (k < 6) CALL(1, "SAFETY_BOUND", compiler, "check", path);
    else if (k == 6) CALL(2, "IO_SIZE", compiler, "check", path);
    else if (OK(compiler, "check", path)) expected(path, "ok\n");
  }
  if (failures == before) puts("resource limits: 9 checks passed");
}

static void bad_inputs(void) {
  const char *src = "examples/entries.lang";
  CALL(2, NULL, compiler);
  CALL(2, "IO", compiler, "check", "build/check/missing.lang");
  CALL(2, "IO", compiler, "build", src, "-o", "build/check/no-such-dir/out.wasm");
  CALL(2, "EVAL_ARGS", compiler, "eval", src, "addPrice", "1");
  CALL(2, "EVAL_ARGS", compiler, "eval", src, "addPrice", "x", "1");
  CALL(2, "EVAL_ARGS", compiler, "eval", src, "addPrice", "18446744073709551616", "1");
  CALL(2, "EVAL_ARGS", compiler, "eval", src, "addPrice", "000000000000000000001", "1");
  CALL(2, "EVAL_ARGS", compiler, "eval", src, "pick", "2", "4", "9");
  CALL(1, "EVAL_ENTRY", compiler, "eval", src, "nope");
  CALL(1, "SAFETY_OVERFLOW", compiler, "eval", "test/safety/add.lang", "addPrice",
       "18446744073709551615", "1");
  if (OK("node", "test/run-wasm.mjs", "build/check/examples-entries.wasm", "pick", "2", "4", "9"))
    expected("malformed flag", "0\n");
}

static void roundtrip(const char *source, const char *answer) {
  const char *first = "build/check/print.lang", *second = "build/check/roundtrip.lang";
  if (!write_file(first, source) || !OK(compiler, "eval", first, "value")) return;
  FILE *f = fopen(second, "w");
  if (!f) { fail("open %s", second); return; }
  int n = fprintf(f, "def value : Unit -> Nat -> Nat -> Nat := %s\ndef answer : Nat := value unit 9 4\n", out);
  if (fclose(f) || n < 0) { fail("write %s", second); return; }
  if (!read_file(second, out, sizeof out)) return;
  fprintf(trace, "\nfile %s\n%s\n", second, out);
  if (OK(compiler, "eval", second, "answer")) expected(second, answer);
}

static void review(void) {
  unsigned before = failures;
  const char *path = "build/check/review.lang";
  roundtrip("def keep : Nat -> Nat -> Nat := fun x y => x\n"
            "def value : Unit -> Nat -> Nat -> Nat := fun u y => keep y\n", "9\n");
  roundtrip("def value : Unit -> Nat -> Nat -> Nat := fun u => natSub\n", "5\n");
  if (write_file(path, "def constant : Unit -> Flag := fun u => flagYes\n"
                       "def value : Unit -> Flag := fun flagYes => constant flagYes\n"))
    CALL(1, "REFUSE_NAME", compiler, "eval", path, "value");
  if (write_file(path, "def constant : Unit -> Flag := fun u => flagYes\n"
                       "def value : Unit -> Flag := fun redValue => constant redValue\n") &&
      OK(compiler, "eval", path, "value")) {
    char second[512];
    int n = snprintf(second, sizeof second, "def value : Unit -> Flag := %.256s\n"
                     "def answer : Nat := flagIf (value unit) 1 2\n", out);
    if (n < 0 || (size_t)n >= sizeof second || strlen(out) > 256) fail("long Flag form");
    else if (write_file(path, second) && OK(compiler, "eval", path, "answer"))
      expected("constructor capture", "1\n");
  }
  if (write_file(path, "def constant : Unit -> Color := fun u => red\n"
                       "def value : Unit -> Color := fun red => constant red\n"))
    CALL(1, "REFUSE_FORMER", compiler, "check", path);
  if (write_file(path, "def input : Sum Nat Nat := inl 7\n"
                       "def output : Sum Nat Flag := bind input (fun x => inr flagYes)\n"
                       "def right : Sum Nat Nat := inr 7\n"
                       "def mapped : Sum Nat Flag := bind right (fun x => inr flagYes)\n")) {
    if (OK(compiler, "eval", path, "output")) expected("sum error", "inl 7\n");
    if (OK(compiler, "eval", path, "mapped")) expected("sum success", "inr flagYes\n");
  }
  if (write_file(path, "def value : List Nat := fold (fun xs => cons 0 xs) nil 10000\n"))
    CALL(1, "SAFETY_BOUND", compiler, "eval", path, "value");
  {
    FILE *pf = fopen(path, "w");
    if (!pf) fail("open %s", path);
    else {
      fputs("def value : Unit -> Unit := fun ", pf);
      for (int i = 0; i < 33000; i++) fputc('a', pf);
      fputs(" => ", pf);
      for (int i = 0; i < 33000; i++) fputc('a', pf);
      fputc('\n', pf);
      if (fclose(pf)) fail("write %s", path);
      else if (OK(compiler, "check", path))
        CALL(1, "EVAL_PRINT", compiler, "eval", path, "value");
    }
  }
  {
    FILE *nf = fopen(path, "w");
    if (!nf) fail("open %s", path);
    else {
      fputs("def ", nf);
      for (int i = 0; i < 256; i++) fputc('a', nf);
      fputs(" : Nat := 0\ndef good : Nat := 0\n", nf);
      if (fclose(nf)) fail("write %s", path);
      else if (CALL(1, "SAFETY_LOWER", compiler, "check", path) && strstr(err, ": good:"))
        fail("entry blame misattributed to good: %.200s", err);
    }
  }
  char want[2048] = "", part[24];
  FILE *f = fopen(path, "w");
  if (!f) { fail("open %s", path); return; }
  fputs("def value : ", f);
  for (int i = 0; i < 70; i++) fputs("Unit -> ", f);
  fputs("Unit := fun ", f);
  for (int i = 0; i < 70; i++) {
    fprintf(f, "u%d ", i);
    snprintf(part, sizeof part, "fun u%d => ", i);
    strcat(want, part);
  }
  strcat(want, "u69\n");
  fputs("=> u69\n", f);
  if (fclose(f)) fail("write %s", path);
  if (OK(compiler, "eval", path, "value")) expected("70 binders", want);
  if (failures == before) puts("review regressions: passed");
}

static void native(void) {
  const char *words[] = {"test/native/words.lang", "test/native/word-laws.lang", NULL};
  scratch = NATIVE;
  if (!assemble(NATIVE "words.lang", words) ||
      !OK(compiler, "check", NATIVE "words.lang") || !expected("native words", "ok\n")) return;
  suite("examples", "test/eval/expect.txt", 10);
  suite("test/safety", "test/safety/calls.txt", 6);
  if (evals != 88 || modules != 16 || entries != 56 || compared != 3079)
    fail("incomplete S9 scalar grid");
  /* The native words add 10 evaluations, 1 module, 5 entries and 12 comparisons. */
  module("native", NATIVE "words.lang", "words", "test/native/calls.txt", NATIVE_WORDS);
  if (evals != 98 || modules != 17 || entries != 61 || compared != 3091 || mismatches)
    fail("incomplete native scalar comparisons");
  if (failures) return;
  printf("C11: %u scalar modules, %u entries, %u comparisons including 2 invalid flags\n",
         modules, entries, compared);
  native_checks();
}

int main(int argc, char **argv) {
  int cell_only = argc >= 2 && !strcmp(argv[1], "--cells");
  int terminal_only = argc >= 2 && !strcmp(argv[1], "--terminal");
  int search_only = argc >= 2 && !strcmp(argv[1], "--search");
  int embedding_only = argc >= 2 && !strcmp(argv[1], "--embedding");
  int authority_only = argc >= 2 && !strcmp(argv[1], "--authority");
  int delivery_only = argc >= 2 && !strcmp(argv[1], "--delivery");
  int reader_only = argc >= 2 && !strcmp(argv[1], "--reader");
  int worked_only = argc >= 2 && !strcmp(argv[1], "--worked");
  int protocol_only = argc >= 2 && !strcmp(argv[1], "--protocol");
  run_only = argc >= 2 && !strcmp(argv[1], "--run");
  native_only = argc >= 2 && !strcmp(argv[1], "--c11");
  component_only = argc >= 2 && !strcmp(argv[1], "--component");
  int focused = cell_only || terminal_only || search_only || embedding_only || authority_only ||
                delivery_only || reader_only || worked_only || protocol_only || run_only || native_only ||
                component_only || (argc >= 2 && !strcmp(argv[1], "--store"));
  if (argc == 2 + focused) compiler = argv[1 + focused];
  if (argc > 2 + focused) return 2;
  trace = fopen(cell_only ? "build/check/cells.txt" :
                terminal_only ? "build/check/terminal.txt" :
                search_only ? "build/check/search.txt" :
                embedding_only ? "build/check/embedding.txt" :
                authority_only ? "build/check/authority.txt" :
                delivery_only ? "build/check/delivery.txt" :
                reader_only ? "build/check/reader.txt" :
                worked_only ? "build/check/worked.txt" :
                protocol_only ? "build/check/protocol.txt" :
                run_only ? "build/check/run.txt" :
                native_only ? NATIVE "commands.txt" :
                component_only ? COMPONENT "commands.txt" :
                focused ? "build/check/storage.txt" : "build/check/commands.txt", "w");
  if (!trace) return 2;
  if (focused) {
    if (cell_only) cells();
    else if (terminal_only) terminal();
    else if (search_only) search();
    else if (embedding_only) embedding();
    else if (authority_only) authority();
    else if (delivery_only) delivery();
    else if (reader_only) reader();
    else if (worked_only) worked();
    else if (protocol_only) protocol();
    else if (run_only) executable();
    else if (native_only) native();
    else if (component_only) component_checks();
    else store_tests();
    if (ferror(trace)) fail("write trace");
    if (fclose(trace)) fail("close trace");
    return failures != 0;
  }
  if (ascii_byte(128) || ascii_byte(0) || !ascii_byte('x') || !ascii_byte('\n'))
    fail("bad source character check");
  if (!unsafe_wasm_op("0000dd: 03 40 | loop\n") ||
      !unsafe_wasm_op("0000de: 00 | unreachable\n") ||
      unsafe_wasm_op("00001a func[0] <unreachable>:\n 00001b: 42 00 | i64.const 0\n"))
    fail("bad wasm opcode scan");
  review_text();
  refused("parse", 9);
  refused("check", 19);
  refused("ir", 5);
  refused("safety", 38);
  refused("cube", 107);
  suite("test/cube", NULL, 43);
  cells();
  terminal();
  search();
  embedding();
  suite("examples", "test/eval/expect.txt", 10);
  suite("test/safety", "test/safety/calls.txt", 6);
  bad_inputs();
  limits();
  review();
  authority();
  delivery();
  reader();
  worked();
  protocol();
  store_tests();
  if (scalar("trap\n") || scalar("") || scalar("18446744073709551616\n"))
    fail("an invalid answer could agree");
  if (ferror(trace)) fail("write trace");
  if (fclose(trace)) fail("close trace");
  printf("evals: %u checked\n", evals);
  printf("ir: %u lowered, %u entries\n", lowered, entries);
  printf("wasm: %u modules valid\n", modules);
  printf("differential: %u cases, %u mismatches\n", compared, mismatches);
  printf("gate: %u failures\n", failures);
  return failures != 0;
}
