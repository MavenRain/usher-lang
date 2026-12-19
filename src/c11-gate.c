/* Gate the actual source before renaming it. This is part of the
   POSIX compiler. The generated program uses only hosted C11. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "c11.h"
#include "run.h"
#include "target.h"

extern const unsigned char bridge_source[];
extern const size_t bridge_source_len;

enum { UNIT, HOST, BRIDGE, MODULE, INPUT, EXPECTED, ACTUAL, ERRORS, BINARY, FILES };
static char *const names[FILES] = {
  "unit.c", "check.c", "bridge.mjs", "ref.wasm", "input", "expected", "actual", "errors", "./probe"
};

typedef struct {
  char dir[4096], file[FILES][4096];
} Work;

/* A private sibling directory gives the final rename one filesystem. */
static int prepare(Work *w, const char *path) {
  if (!*path || strlen(path) >= sizeof w->dir) return 0;
  const char *slash = strrchr(path, '/');
  int length = slash ? (int)(slash + 1 - path) : 0;
  int n = snprintf(w->dir, sizeof w->dir, "%s%.*s.usher-XXXXXX", *path == '/' ? "" : "./", length, path);
  if (n < 0 || (size_t)n + 16 >= sizeof w->dir || !mkdtemp(w->dir)) return 0;
  for (unsigned i = 0; i < FILES; i++) {
    int k = snprintf(w->file[i], sizeof w->file[i], "%s/%s", w->dir, names[i]);
    if (k < 0 || (size_t)k >= sizeof w->file[i]) {
      rmdir(w->dir);
      return 0;
    }
  }
  return 1;
}

static int redirect(const char *path, int fd, int flags) {
  int source = open(path, flags, 0600);
  if (source < 0) return 0;
  if (source == fd) return 1;
  int ok = dup2(source, fd) >= 0;
  return !close(source) && ok;
}

static int invoke(const Work *w, char **args, const char *step, Diag *d) {
  int status, flags = O_WRONLY | O_CREAT | O_TRUNC;
  /* TinyCC passes the executable name on to a signing tool. Give
     every tool fixed local names. Only the child changes directory. */
  pid_t child = fork();
  if (child < 0) return diag_fail(d, "IO", NULL, "cannot fork for %s", step);
  if (!child) {
    if (chdir(w->dir) || !redirect(names[INPUT], 0, O_RDONLY) ||
        !redirect(names[ACTUAL], 1, flags) || !redirect(names[ERRORS], 2, flags))
      _exit(126);
    execvp(args[0], args);
    _exit(127);
  }
  while (waitpid(child, &status, 0) < 0)
    if (errno != EINTR) return diag_fail(d, "IO", NULL, "cannot wait for %s", step);
  if (WIFEXITED(status) && WEXITSTATUS(status) == 127)
    return diag_fail(d, "C11_TOOL", NULL, "cannot start %s", step);
  if (WIFEXITED(status) && WEXITSTATUS(status) == 126)
    return diag_fail(d, "IO", NULL, "cannot set up %s", step);
  FILE *err = fopen(w->file[ERRORS], "rb");
  if (!err) return diag_fail(d, "IO", NULL, "cannot read tool diagnostics");
  char line[256];
  int quiet = 0;
  if (fgets(line, sizeof line, err)) line[strcspn(line, "\r\n")] = 0;
  else {
    line[0] = 0;
    quiet = feof(err) && !ferror(err);
  }
  if (fclose(err) || !WIFEXITED(status) || WEXITSTATUS(status) || !quiet)
    return diag_fail(d, "C11_TOOL", NULL, "%s failed%s%s", step, *line ? ": " : "", line);
  return 1;
}

static int compare(const Work *w, const char *tool, int header, Diag *d) {
  FILE *got = fopen(w->file[ACTUAL], "rb"), *want = fopen(w->file[EXPECTED], "rb");
  int ok = got && want;
  if (ok && header) {
    char line[128];
    ok = fgets(line, sizeof line, got) &&
         !strcmp(line, "sim.current.function sim.events.function run.function memory.memory\n");
  }
  unsigned row = 1;
  while (ok) {
    int a = fgetc(got), b = fgetc(want);
    if (a != b) ok = 0;
    if (a == EOF) break;
    if (ok && a == '\n') row++;
  }
  if (ok && (ferror(got) || ferror(want))) ok = 0;
  if (got && fclose(got)) ok = 0;
  if (want && fclose(want)) ok = 0;
  return ok || diag_fail(d, "C11_COMPARE", NULL, "%s disagrees with control at row %u", tool, row);
}

#define STRICT_CLANG "clang", "-std=c11", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", "-Wconversion", "-Wvla"

static int check_tools(const Work *w, int draft, Diag *d) {
  char *src = names[UNIT], *host = names[HOST], *exe = names[BINARY];
  char *node[] = {"node", names[BRIDGE], names[MODULE], draft ? "--sim" : "-", NULL};
  /* A linker can match names despite incompatible C declarations.
     Check both sides together before running any native probe. */
  char *types[] = {STRICT_CLANG, "-fsyntax-only", "-include", host, src, NULL};
  char *tiny[] = {"tcc", "-std=c11", "-Wall", "-Werror", src, host, "-o", exe, NULL};
  char *clang[] = {STRICT_CLANG, "-O2", src, host, "-o", exe, NULL};
  char *san[] = {STRICT_CLANG, "-O1", "-fsanitize=address,undefined",
                 "-fno-sanitize-recover=all", src, host, "-o", exe, NULL};
  const struct { char **args; const char *compiler, *probe; } builds[] = {
    {tiny, "TinyCC", "TinyCC probe"}, {clang, "strict Clang", "strict Clang probe"},
    {san, "Clang with ASan and UBSan", "ASan and UBSan probe"}
  };
  char *run[] = {exe, NULL};
  if (!invoke(w, types, "C interface", d) ||
      !invoke(w, node, "Node", d) || !compare(w, "Wasm", draft, d)) return 0;
  for (unsigned i = 0; i < sizeof builds / sizeof builds[0]; i++) {
    if (!invoke(w, builds[i].args, builds[i].compiler, d) ||
        !invoke(w, run, builds[i].probe, d) || !compare(w, builds[i].probe, 0, d)) return 0;
    if (unlink(w->file[BINARY])) return diag_fail(d, "IO", NULL, "cannot remove C probe");
  }
  return 1;
}

static int controls(Work *w, const Machine *m, const IrProgram *user, const char *entry,
                    const IrProgram *provider) {
  FILE *host = fopen(w->file[HOST], "wb"), *input = fopen(w->file[INPUT], "wb");
  FILE *answers = fopen(w->file[EXPECTED], "wb"), *bridge = fopen(w->file[BRIDGE], "wb");
  FILE *wasm = fopen(w->file[MODULE], "w+b");
  int ok = host && input && answers && bridge && wasm &&
           fwrite(bridge_source, 1, bridge_source_len, bridge) == bridge_source_len &&
           c11_sample(m, user, entry, host, input, answers) &&
           (entry ? write_run(user, entry, provider, wasm, m->diag) :
                    target_write(user, TARGET_PART_MAIN, wasm, stderr)) &&
           validate_module(wasm, m->diag);
  if (host && fclose(host)) ok = 0;
  if (input && fclose(input)) ok = 0;
  if (answers && fclose(answers)) ok = 0;
  if (bridge && fclose(bridge)) ok = 0;
  if (wasm && fclose(wasm)) ok = 0;
  return ok || diag_fail(m->diag, "C11_CONTROL", NULL, "cannot prepare reference values");
}

int build_c11(Machine *m, const IrProgram *user, const char *entry, const char *path) {
  Diag *d = m->diag;
  IrProgram provider = {0};
  if (entry && !provider_program(m->arena, &provider, d)) return 1;
  Work w;
  if (!prepare(&w, path)) return diag_fail(d, "IO", NULL, "cannot prepare '%s'", path) + 2;
  FILE *out = fopen(w.file[UNIT], "wb");
  int status = 0;
  if (!out) status = diag_fail(d, "IO", NULL, "cannot open C source") + 2;
  else {
    if (!write_c11(user, entry, &provider, out, d)) status = ferror(out) ? 2 : 1;
    if (fclose(out) && !status) status = diag_fail(d, "IO", NULL, "cannot close C source") + 2;
  }
  if (!status && (!controls(&w, m, user, entry, &provider) || !check_tools(&w, entry != NULL, d)))
    status = 2;
  for (unsigned i = HOST; i < FILES; i++)
    if (unlink(w.file[i]) && errno != ENOENT && !status)
      status = diag_fail(d, "IO", NULL, "cannot clean up C checks") + 2;
  if (!status && rename(w.file[UNIT], path))
    status = diag_fail(d, "IO", NULL, "cannot write '%s'", path) + 2;
  if (status) unlink(w.file[UNIT]);
  rmdir(w.dir);
  return status;
}
