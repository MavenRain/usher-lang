/* Run after the three target comparisons. Keep all new products in
   their own directory and all test data synthetic. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "fixtures.h"
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
int test_sponge(void);
int test_field(void);
int test_proximity(void);
int test_identity(void);
int test_words(void);
int test_binding(void);
int test_machine(void);
int test_grid(int prove);
int test_arguments(void);

#define ROOT "build/check/execution/"
#define PROGRAM "build/execution"
#define COMPILER "build/langc"
#define TEST "test/execution/"

static int equal_file(const char *path, const char *expected, FILE *log) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  int ok = 1, ch;
  while ((ch = fgetc(f)) != EOF) {
    if (fputc(ch, log) == EOF) ok = 0;
    if (!*expected || *expected++ != ch) ok = 0;
  }
  if (*expected || ferror(f)) ok = 0;
  return !fclose(f) && ok;
}

static int command(FILE *log, int status, const char *out, const char *err, char **argv) {
  posix_spawn_file_actions_t actions;
  pid_t pid;
  int result;
  for (unsigned i = 0; argv[i]; i++) fprintf(log, "%s%s", i ? " " : "", argv[i]);
  fprintf(log, "\nexpected %d\n", status);
  if (posix_spawn_file_actions_init(&actions)) return 0;
  int flags = O_CREAT | O_TRUNC | O_WRONLY;
  int rc = posix_spawn_file_actions_addopen(&actions, 1, ROOT "stdout", flags, 0600) ||
           posix_spawn_file_actions_addopen(&actions, 2, ROOT "stderr", flags, 0600) ||
           posix_spawn(&pid, argv[0], &actions, NULL, argv, environ);
  posix_spawn_file_actions_destroy(&actions);
  if (rc) return 0;
  while (waitpid(pid, &result, 0) < 0) if (errno != EINTR) return 0;
  if (!WIFEXITED(result)) return 0;
  fprintf(log, "exit %d\nstdout\n", WEXITSTATUS(result));
  int output = equal_file(ROOT "stdout", out, log);
  fputs("stderr\n", log);
  int errors = equal_file(ROOT "stderr", err, log);
  return status == WEXITSTATUS(result) && output && errors && !ferror(log);
}

static int join(const char *path, const char *const *files) {
  FILE *out = fopen(path, "wb");
  if (!out) return 0;
  int ok = 1;
  for (unsigned i = 0; ok && files[i]; i++) {
    FILE *in = fopen(files[i], "rb");
    if (!in) {
      ok = 0;
      break;
    }
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) != 0)
      if (fwrite(buf, 1, n, out) != n) {
        ok = 0;
        break;
      }
    if (ferror(in) || fputc('\n', out) == EOF) ok = 0;
    if (fclose(in)) ok = 0;
  }
  return !fclose(out) && ok;
}

static int laws(FILE *log) {
  const char *const parts[] = {
    "build/check/run-worked.lang", "test/component/model.lang", TEST "observations.lang",
    TEST "record.lang", TEST "laws.lang", NULL
  };
  static const char *const names[] = {
    "finalPrefix", "paidCurrent", "freeEvents", "lostWrite", "substitutedRequest",
    "extraBudget", "repeatJournal"
  };
  char *passed[] = {COMPILER, "check", ROOT "unit.lang", NULL};
  char *abi[] = {COMPILER, "abi", ROOT "unit.lang", NULL};
  if (!join(passed[2], parts) || !command(log, 0, "ok\n", "", passed) ||
      !command(log, 0, "", "", abi)) return 0;
  for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) {
    char input[96], check[96], error[192];
    snprintf(input, sizeof input, TEST "%s.lang", names[i]);
    snprintf(check, sizeof check, ROOT "%s.lang", names[i]);
    snprintf(error, sizeof error,
             "langc: CUBE_TYPE: %s: the inferred type differs from the expected type\n", names[i]);
    const char *bad[] = {passed[2], input, NULL};
    char *reject[] = {COMPILER, "check", check, NULL};
    if (!join(check, bad) || !command(log, 1, "", error, reject)) return 0;
  }
  puts("execution: 6 laws, empty proof ABI and 7 false claims checked");
  return 1;
}

static int file(const char *name, const unsigned char *bytes, size_t count) {
  FILE *f = fopen(name, "wb");
  if (!f) return 0;
  int ok = fwrite(bytes, 1, count, f) == count;
  return !fclose(f) && ok;
}

#define DRAFT "draft", "provider/draft.lang", "reviewThis"

static int cli(FILE *log) {
  char dir[] = ROOT "session-XXXXXX", path[4][96];
  ExampleRun sample;
  if (!mkdtemp(dir)) return 0;
  for (unsigned i = 0; i < 4; i++) snprintf(path[i], sizeof path[i], "%s/%u", dir, i);
  example_run(RECEIPT, &sample);
  if (!file(ROOT "sample.trace", sample.data, sizeof sample.data)) return 0;
  char *prove[] = {PROGRAM, "prove", DRAFT, ROOT "sample.trace", path[0], path[1],
                   path[2], path[3], NULL};
  char *verify[] = {PROGRAM, "verify", DRAFT, path[0], path[1], NULL};
  char *evidence[] = {PROGRAM, "open-evidence", DRAFT, path[0], path[2], NULL};
  char *result[] = {PROGRAM, "open-result", DRAFT, path[0], path[3], NULL};
  prove[5] = ROOT "wrong-length.trace";
  unsigned char wrong[225] = {0};
  memcpy(wrong, sample.data, sizeof sample.data);
  for (size_t i = 223; i <= 225; i += 2)
    if (!file(prove[5], wrong, i) ||
        !command(log, 2, "", "execution: need a 224-byte trace\n", prove)) return 0;
  prove[5] = ROOT "sample.trace";
  prove[9] = path[2];
  if (!command(log, 2, "", "execution: need four new writable paths\n", prove)) return 0;
  prove[9] = path[3];
  /* A missing last read has no final report. Leave all destinations
     available for the complete neighbor. */
  sample.data[10] = 0;
  if (!file(ROOT "pending.trace", sample.data, sizeof sample.data)) return 0;
  prove[5] = ROOT "pending.trace";
  if (!command(log, 1, "", "execution: cannot prove recording\n", prove)) return 0;
  prove[5] = ROOT "sample.trace";
  mode_t saved = umask(0);
  int proved = command(log, 0, "ok\n", "", prove);
  umask(saved);
  if (!proved ||
      !command(log, 2, "", "execution: need four new writable paths\n", prove)) return 0;
  const long sizes[] = {176, 8433500, 256, 48};
  for (unsigned i = 0; i < 4; i++) {
    struct stat st;
    if (lstat(path[i], &st) || !S_ISREG(st.st_mode) || (st.st_mode & 0777) != 0600 ||
        st.st_size != sizes[i]) return 0;
  }
  char fresh[3][96], sentinel[96], missing[104];
  for (unsigned i = 0; i < 3; i++) snprintf(fresh[i], sizeof fresh[i], "%s/f%u", dir, i);
  snprintf(sentinel, sizeof sentinel, "%s/keep", dir);
  snprintf(missing, sizeof missing, "%s/missing/3", dir);
  static const unsigned char keep[4] = {'k', 'e', 'e', 'p'};
  if (!file(sentinel, keep, sizeof keep)) return 0;
  char *partial[] = {PROGRAM, "prove", DRAFT, ROOT "sample.trace",
                     fresh[0], fresh[1], fresh[2], sentinel, NULL};
  if (!command(log, 2, "", "execution: need four new writable paths\n", partial)) return 0;
  FILE *sf = fopen(sentinel, "rb");
  unsigned char got[5];
  if (!sf) return 0;
  size_t sn = fread(got, 1, sizeof got, sf);
  if (fclose(sf) || sn != sizeof keep || memcmp(got, keep, sizeof keep)) return 0;
  for (unsigned i = 0; i < 3; i++) {
    struct stat st;
    if (lstat(fresh[i], &st) == 0 || errno != ENOENT) return 0;
  }
  partial[9] = missing;
  if (!command(log, 2, "", "execution: need four new writable paths\n", partial)) return 0;
  for (unsigned i = 0; i < 3; i++) {
    struct stat st;
    if (lstat(fresh[i], &st) == 0 || errno != ENOENT) return 0;
  }
  if (!command(log, 0, "ok\n", "", verify) || !command(log, 0, "ok\n", "", evidence) ||
      !command(log, 0, "ok\n", "", result)) return 0;
  verify[5] = path[2];
  if (!command(log, 2, "", "execution: need a 176-byte statement\n", verify)) return 0;
  verify[5] = path[0];
  verify[6] = path[3];
  if (!command(log, 1, "", "execution: proof rejected\n", verify)) return 0;
  verify[6] = path[1];
  result[6] = path[2];
  evidence[6] = path[3];
  if (!command(log, 2, "", "execution: cannot read opening\n", result) ||
      !command(log, 2, "", "execution: cannot read opening\n", evidence)) return 0;
  verify[4] = "anyDraft";
  if (!command(log, 1, "", "execution: proof rejected\n", verify)) return 0;
  puts("execution: TinyCC proof, separate openings, entry binding and no overwrite checked");
  return 1;
}

static int focused(void) {
  FILE *log = fopen(ROOT "commands.txt", "w");
  if (!log) return 0;
  int ok = laws(log) && test_sponge() && test_field() && test_proximity() &&
           test_identity() && test_words() && test_binding() && test_machine() &&
           test_grid(0) && cli(log);
  return !fclose(log) && ok;
}

int main(int argc, char **argv) {
  umask(077);
  if (argc == 2 && !strcmp(argv[1], "proofs")) return !(test_arguments() && test_grid(1));
  if (argc != 1) return 2;
  if (focused()) return 0;
  fprintf(stderr, "execution checks failed, see " ROOT "commands.txt\n");
  return 1;
}
