/* Exercise the real CLI. Keep distinct transcripts under a fresh directory. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "test.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sqlite3.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
char folder[] = "build/check/tools/run-XXXXXX";
const char *compiler = "build/langc";
static FILE *trace;
static unsigned calls;
static char output[1048578], errors[16384];

int start(pid_t *pid, const char *const *args, const char *err,
          const char *out, const int *inpipe, const int *outpipe) {
  posix_spawn_file_actions_t f;
  if (posix_spawn_file_actions_init(&f)) return 0;
  int rc = posix_spawn_file_actions_addopen(&f, 2, err, O_WRONLY | O_CREAT | O_EXCL, 0600);
  if (out) {
    if (!rc) rc = posix_spawn_file_actions_addopen(&f, 0, "/dev/null", O_RDONLY, 0);
    if (!rc) rc = posix_spawn_file_actions_addopen(&f, 1, out, O_WRONLY | O_CREAT | O_EXCL, 0600);
  } else {
    if (!rc) rc = posix_spawn_file_actions_adddup2(&f, inpipe[0], 0);
    if (!rc) rc = posix_spawn_file_actions_adddup2(&f, outpipe[1], 1);
    for (int i = 0; i < 2 && !rc; i++) {
      rc = posix_spawn_file_actions_addclose(&f, inpipe[i]);
      if (!rc) rc = posix_spawn_file_actions_addclose(&f, outpipe[i]);
    }
  }
  /* A closed reader must exercise the child's handling of SIGPIPE.
     Do not let it inherit the test client's ignored signal. */
  posix_spawnattr_t attr;
  if (!rc) rc = posix_spawnattr_init(&attr);
  if (!rc) {
    sigset_t defaults, mask;
    rc = sigemptyset(&defaults) || sigaddset(&defaults, SIGPIPE) || sigemptyset(&mask);
    if (!rc) rc = posix_spawnattr_setsigdefault(&attr, &defaults);
    if (!rc) rc = posix_spawnattr_setsigmask(&attr, &mask);
    if (!rc) rc = posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK);
    if (!rc) rc = posix_spawn(pid, compiler, &f, &attr, (char *const *)args, environ);
    posix_spawnattr_destroy(&attr);
  }
  posix_spawn_file_actions_destroy(&f);
  return !rc;
}

int exited(pid_t pid, int status) {
  int code;
  pid_t found;
  do { found = waitpid(pid, &code, 0); } while (found < 0 && errno == EINTR);
  if (found != pid || !WIFEXITED(code)) return 0;
  fprintf(trace, "exit %d\n", WEXITSTATUS(code));
  return WEXITSTATUS(code) == status;
}

void reap_failed(pid_t pid) {
  int code;
  pid_t found = 0;
  for (int attempt = 0; attempt < 2; attempt++) {
    for (int i = 0; i < 40; i++) {
      do { found = waitpid(pid, &code, WNOHANG); } while (found < 0 && errno == EINTR);
      if (found != 0) return;
      struct pollfd idle = {-1, 0, 0};
      (void)poll(&idle, 0, 50);
    }
    if (kill(pid, attempt == 0 ? SIGTERM : SIGKILL) < 0 && errno == ESRCH) break;
  }
  do { found = waitpid(pid, &code, 0); } while (found < 0 && errno == EINTR);
}

static int read_text(const char *path, char *data, size_t cap) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  size_t n = fread(data, 1, cap, f);
  int ok = n < cap && !memchr(data, 0, n) && !ferror(f);
  if (ok) data[n] = 0;
  return !fclose(f) && ok;
}

int empty_file(const char *path) {
  char text[1];
  return read_text(path, text, sizeof text);
}

static int save(char path[128], const char *text) {
  /* Retain each generated input. The name also tests JSON escaping. */
  snprintf(path, 128, "%s/path\"\\%u.lang", folder, calls + 1);
  int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
  if (fd < 0) return 0;
  FILE *f = fdopen(fd, "wb");
  if (!f) {
    close(fd);
    return 0;
  }
  int ok = fputs(text, f) >= 0;
  return !fclose(f) && ok;
}

/* Let the independent SQLite JSON reader check the actual wire values.
   Only fixed expressions from these tests are used as SQL. */
int json_test(const char *json, const char *sql, const char *expected) {
  sqlite3 *db = NULL;
  sqlite3_stmt *s = NULL;
  int ok = sqlite3_open(":memory:", &db) == SQLITE_OK &&
           sqlite3_prepare_v2(db, sql, -1, &s, NULL) == SQLITE_OK &&
           sqlite3_bind_text(s, 1, json, -1, SQLITE_STATIC) == SQLITE_OK &&
           (!expected || sqlite3_bind_text(s, 2, expected, -1, SQLITE_STATIC) == SQLITE_OK) &&
           sqlite3_step(s) == SQLITE_ROW && sqlite3_column_int(s, 0) == 1;
  if (sqlite3_finalize(s) != SQLITE_OK) ok = 0;
  if (db && sqlite3_close(db) != SQLITE_OK) ok = 0;
  return ok;
}

static int run(int status, const char *const *args) {
  char out[128], err[128];
  pid_t pid;
  calls++;
  snprintf(out, sizeof out, "%s/%u.out", folder, calls);
  snprintf(err, sizeof err, "%s/%u.err", folder, calls);
  fprintf(trace, "%u", calls);
  for (unsigned i = 0; args[i]; i++) fprintf(trace, " %s", args[i]);
  fputc('\n', trace);
  REQUIRE(!fflush(trace));
  REQUIRE(start(&pid, args, err, out, NULL, NULL));
  REQUIRE(exited(pid, status));
  REQUIRE(read_text(out, output, sizeof output) && read_text(err, errors, sizeof errors));
  return 1;
}

#define RUN(s,...) run(s, (const char *const []){compiler, __VA_ARGS__, NULL})
#define OK(...) (RUN(0, __VA_ARGS__) && !*errors)
#define EX "examples/skill/"

static int progress(const char *json, const char *counts) {
  return json_test(json, "SELECT json_valid(?1) AND "
    "json_type(?1,'$.counts.parsed')='integer' AND json_type(?1,'$.counts.typed')='integer' AND "
    "json_type(?1,'$.counts.laws_discharged')='integer' AND printf('%d %d %d',"
    "json_extract(?1,'$.counts.parsed'),json_extract(?1,'$.counts.typed'),"
    "json_extract(?1,'$.counts.laws_discharged'))=?2", counts);
}

static int report_output(int status, const char *counts, const char *code,
                         const char *subject, const char *hint) {
  REQUIRE(!*errors && *output && strchr(output, '\n') == output + strlen(output) - 1);
  REQUIRE(progress(output, counts));
  if (!status)
    return json_test(output, "SELECT json_type(?1,'$.ok')='true' AND "
                     "json_type(?1,'$.diagnostic')='null'", NULL);
  REQUIRE(json_test(output, "SELECT json_type(?1,'$.ok')='false' AND "
    "json_extract(?1,'$.diagnostic.code')=?2 AND json_type(?1,'$.diagnostic.message')='text' AND "
    "length(json_extract(?1,'$.diagnostic.message'))>0", code));
  REQUIRE(json_test(output, "SELECT CASE WHEN ?2='-' THEN json_type(?1,'$.diagnostic.definition')='null' "
    "ELSE json_extract(?1,'$.diagnostic.definition')=?2 END", subject));
  REQUIRE(json_test(output, "SELECT json_type(?1,'$.diagnostic.hint')='text' AND "
    "instr(json_extract(?1,'$.diagnostic.hint'),?2)>0", hint));
  return 1;
}

static int report(int status, const char *file, const char *counts, const char *code,
                  const char *subject, const char *hint) {
  REQUIRE(RUN(status, "check", "--json", file));
  return report_output(status, counts, code, subject, hint);
}

static int closed_help(void) {
  char err[128];
  int b[2];
  if (pipe(b) != 0) return 0;
  close(b[0]);
  snprintf(err, sizeof err, "%s/help-pipe.err", folder);
  posix_spawn_file_actions_t f;
  if (posix_spawn_file_actions_init(&f)) {
    close(b[1]);
    return 0;
  }
  int rc = posix_spawn_file_actions_addopen(&f, 0, "/dev/null", O_RDONLY, 0);
  if (!rc) rc = posix_spawn_file_actions_adddup2(&f, b[1], 1);
  if (!rc) rc = posix_spawn_file_actions_addclose(&f, b[1]);
  if (!rc) rc = posix_spawn_file_actions_addopen(&f, 2, err, O_WRONLY | O_CREAT | O_EXCL, 0600);
  posix_spawnattr_t attr;
  pid_t pid = -1;
  const char *args[] = {compiler, "--help", NULL};
  if (!rc) rc = posix_spawnattr_init(&attr);
  if (!rc) {
    sigset_t defaults, mask;
    rc = sigemptyset(&defaults) || sigaddset(&defaults, SIGPIPE) || sigemptyset(&mask);
    if (!rc) rc = posix_spawnattr_setsigdefault(&attr, &defaults);
    if (!rc) rc = posix_spawnattr_setsigmask(&attr, &mask);
    if (!rc) rc = posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK);
    if (!rc) rc = posix_spawn(&pid, compiler, &f, &attr, (char *const *)args, environ);
    posix_spawnattr_destroy(&attr);
  }
  posix_spawn_file_actions_destroy(&f);
  close(b[1]);
  if (rc) return 0;
  return exited(pid, 2) && empty_file(err);
}

static int examples(void) {
  const char *paths[] = {EX "1-limit.lang", EX "2-append.lang", EX "3-slot.lang", EX "4-pins.lang"};
  for (unsigned i = 0; i < 4; i++) {
    REQUIRE(OK("fmt", "--check", paths[i]) && !*output);
    REQUIRE(OK("check", paths[i]) && !strcmp(output, "ok\n"));
    REQUIRE(report(0, paths[i], i == 3 ? "8 8 2" : "2 2 1", NULL, NULL, NULL));
    REQUIRE(OK("abi", paths[i]) && (i < 2 ? *output != 0 : *output == 0));
  }
  REQUIRE(OK("eval", paths[0], "fits", "29") && !strcmp(output, "1\n"));
  REQUIRE(OK("eval", paths[0], "fits", "30") && !strcmp(output, "0\n"));
  REQUIRE(OK("eval", paths[1], "fitsAfter", "28", "1") && !strcmp(output, "1\n"));
  REQUIRE(OK("eval", paths[1], "fitsAfter", "29", "1") && !strcmp(output, "0\n"));
  REQUIRE(OK("eval", paths[1], "fitsAfter", "18446744073709551615", "1") && !strcmp(output, "0\n"));
  return 1;
}

static int reports(char *src) {
  REQUIRE(!progress("{\"counts\":{}}", "0 0 0"));
  REQUIRE(!progress("{\"counts\":{\"parsed\":\"0\",\"typed\":false,\"laws_discharged\":null}}", "0 0 0"));
  REQUIRE(report(0, "examples/laws.lang", "15 15 12", NULL, NULL, NULL));
  REQUIRE(report(0, "examples/equality.lang", "7 7 4", NULL, NULL, NULL));
  REQUIRE(report(0, "test/tools/counts.lang", "7 7 3", NULL, NULL, NULL));
  REQUIRE(report(1, "test/tools/alias-wrong.lang", "2 1 0", "CUBE_TYPE", "stillChecked", "endpoints"));
  REQUIRE(report(1, "test/tools/late.lang", "5 3 1", "CUBE_TYPE", "lastSlot", "endpoints"));
  REQUIRE(report(1, "test/tools/pins-wrong.lang", "8 7 1", "CUBE_TYPE", "addsPin", "endpoints"));
  REQUIRE(report(1, "test/cube/reverse.lang", "1 0 0", "CUBE_VARIANCE", "reverse", "first coordinate"));
  REQUIRE(report(1, "test/cube/boundary.lang", "1 0 0", "CUBE_FACE", "noInterior", "open"));
  REQUIRE(report(1, "test/cube/overlap.lang", "1 0 0", "CUBE_OVERLAP", "clash", "both tubes"));
  REQUIRE(report(1, "test/safety/partial.lang", "2 1 0", "REFUSE_PARTIAL", "partial", "every case"));
  REQUIRE(report(1, "test/safety/past.lang", "1 0 0", "SAFETY_INDEX", "ix", "strictly below"));
  REQUIRE(report(1, "test/safety/former.lang", "1 0 0", "REFUSE_FORMER", "Fake", "Prod"));
  REQUIRE(report(1, "test/safety/kit-lot.lang", "1 1 0", "REFUSE_FORMER", "lotLaw", "Prod"));
  REQUIRE(report(1, "test/safety/erased.lang", "2 2 0", "SAFETY_OVERFLOW", "proof", "checked"));
  REQUIRE(report(1, "test/safety/kit-eta.lang", "1 1 0", "SAFETY_OVERFLOW", "eta", "checked"));
  REQUIRE(report(1, "test/safety/proof.lang", "1 0 0", "SAFETY_OVERFLOW", "bogus", "checked"));
  REQUIRE(report(2, src, "0 0 0", "IO", "-", "path"));
  REQUIRE(RUN(2, "check", "--json") && report_output(2, "0 0 0", "USAGE", "-", "exactly one file"));
  REQUIRE(RUN(2, "check", "--json", src, "extra") && report_output(2, "0 0 0", "USAGE", "-", "exactly one file"));
  REQUIRE(RUN(2, "fmt") && !*output && strstr(errors, "usage"));
  REQUIRE(RUN(2, "fmt", src) && !*output && strstr(errors, "IO"));
  REQUIRE(RUN(2, "mcp", "extra") && !*output && strstr(errors, "usage"));
  REQUIRE(OK("--help") && strstr(output, "check --json") && strstr(output, "fmt") &&
          strstr(output, "mcp") && strstr(output, "--help"));
  REQUIRE(RUN(2, "check") && !*output && strstr(errors, "check --json") &&
          strstr(errors, "fmt") && strstr(errors, "mcp") && strstr(errors, "--help"));
  REQUIRE(closed_help());

  const char *parse[] = {"def a : Nat := 1\ndef b : Nat :=\n",
                         "def a : Nat := 1\ndef b : Nat := 18446744073709551616\n"};
  for (unsigned i = 0; i < 2; i++) {
    char plain[1024];
    REQUIRE(save(src, parse[i]));
    REQUIRE(RUN(1, "check", src) && !*output && strlen(errors) < sizeof plain);
    strcpy(plain, errors);
    REQUIRE(RUN(1, "fmt", src) && !*output && !strcmp(errors, plain));
    REQUIRE(i ? report(1, src, "0 0 0", "LEX_NAT_RANGE", "-", "18446744073709551615")
              : report(1, src, "1 0 0", "PARSE_EXPECT", "b", "parentheses"));
    REQUIRE(strstr(output, "\\\"") && strstr(output, "\\\\"));
  }
  REQUIRE(save(src, "def x : Nat := 1\ndef bad : Nat := missing\ndef z : Nat := 3\n"));
  REQUIRE(report(1, src, "3 1 0", "NAME_UNKNOWN", "bad", "spelling"));
  REQUIRE(save(src, "def x : Eq Nat 1 1 := refl\ndef y : Eq Nat 1 2 := refl\n"));
  REQUIRE(report(1, src, "2 1 1", "TYPE_REFL", "y", "normalized"));
  REQUIRE(save(src, "def x : Eq Nat 1 1 := refl\ndef risky : Nat -> Nat := fun n => natAdd n 1\n"));
  REQUIRE(report(1, src, "2 2 1", "SAFETY_OVERFLOW", "risky", "checked"));
  REQUIRE(save(src, "def twice : Proof ((t : Target) -> Ticket t -> Prod (Ticket t) (Ticket t)) := "
                    "fun t w => pair w w\n"));
  REQUIRE(report(1, src, "1 0 0", "CUBE_AFFINE", "twice", "at most once"));
  return 1;
}

static int formatting(char *src) {
  char canonical[512], db[128], hashes[4][80];
  const char *names[] = {"applyTo", "choose", "quote", "written"};
  const char *paths[] = {"test/tools/surface.lang", "test/tools/surface.want"};
  REQUIRE(read_text(paths[1], canonical, sizeof canonical));
  REQUIRE(RUN(1, "fmt", "--check", paths[0]) && !*output && strstr(errors, "FMT_DIFFERENT"));
  for (unsigned i = 0; i < 2; i++) {
    REQUIRE(OK("fmt", paths[i]) && !strcmp(output, canonical));
    REQUIRE(report(0, paths[i], "4 4 1", NULL, NULL, NULL));
    REQUIRE(OK("eval", paths[i], "choose", "4", "7") && !strcmp(output, "4\n"));
    snprintf(db, sizeof db, "%s/%u.db", folder, i);
    REQUIRE(OK("--db", db, "add", paths[i]));
    for (unsigned j = 0; j < 4; j++) {
      REQUIRE(OK("--db", db, "query", "hash", names[j]));
      REQUIRE(strlen(output) == 65);
      if (!i) strcpy(hashes[j], output);
      else REQUIRE(!strcmp(output, hashes[j]));
    }
  }
  REQUIRE(report(0, "test/tools/shadow.lang", "5 5 1", NULL, NULL, NULL));
  REQUIRE(OK("fmt", "test/tools/shadow.lang") && strstr(output, "(Depth x : Depth)") && save(src, output));
  REQUIRE(OK("fmt", "--check", src));
  REQUIRE(report(0, src, "5 5 1", NULL, NULL, NULL));
  REQUIRE(save(src, "axiom one:Nat\n family F(A B:Type 00):=L(x:A)| R(z t:B)\n"
                    " def rec example:=fun(a:Nat)=>fun f=>a"));
  REQUIRE(OK("fmt", src) && !strcmp(output, "axiom one : Nat\n\n"
          "family F (A B : Type 0) := L (x : A) | R (z t : B)\n\n"
          "def rec example := fun (a : Nat) f => a\n"));
  REQUIRE(report(1, src, "3 0 0", "REFUSE_AXIOM", "one", "proof"));
  REQUIRE(save(src, " \t\r\n"));
  REQUIRE(OK("fmt", src) && !*output);
  REQUIRE(save(src, "-- only\r\n  -- comments"));
  REQUIRE(OK("fmt", src) && !strcmp(output, "-- only\n-- comments\n"));
  return 1;
}

static int limits(char *src) {
  static char text[1048578];
  size_t n = 1048576;
  memset(text, 'x', n + 1);
  text[0] = text[1] = '-';
  REQUIRE(save(src, text));
  REQUIRE(report(2, src, "0 0 0", "IO_SIZE", "-", "1048576"));
  REQUIRE(RUN(2, "fmt", src) && !*output && strstr(errors, "IO_SIZE"));
  text[n] = 0;
  REQUIRE(save(src, text));
  REQUIRE(report(0, src, "0 0 0", NULL, NULL, NULL));
  REQUIRE(RUN(1, "fmt", src) && !*output && strstr(errors, "FMT_SIZE"));
  text[n-1] = '\n';
  REQUIRE(save(src, text));
  REQUIRE(OK("fmt", "--check", src));
  /* Long but shallow spines must not consume one C stack frame per node. */
  strcpy(text, "def many := f");
  size_t at = strlen(text);
  for (unsigned i = 0; i < 50000; i++) {
    text[at++] = ' ';
    text[at++] = 'x';
  }
  text[at] = 0;
  REQUIRE(save(src, text));
  REQUIRE(OK("fmt", src) && save(src, output));
  REQUIRE(OK("fmt", "--check", src));
  strcpy(text, "def many := fun (x");
  at = strlen(text);
  for (unsigned i = 1; i < 50000; i++) {
    text[at++] = ' ';
    text[at++] = 'x';
  }
  strcpy(text + at, " : Nat) => x");
  REQUIRE(save(src, text));
  REQUIRE(OK("fmt", src) && save(src, output));
  REQUIRE(OK("fmt", "--check", src));
  for (unsigned depth = 999; depth <= 1000; depth++) {
    strcpy(text, "def deep := ");
    at = strlen(text);
    for (unsigned i = 0; i < depth; i++) {
      memcpy(text + at, "f (", 3);
      at += 3;
    }
    text[at++] = 'x';
    memset(text + at, ')', depth);
    text[at + depth] = 0;
    REQUIRE(save(src, text));
    if (depth == 999) {
      REQUIRE(OK("fmt", src) && save(src, output));
      REQUIRE(OK("fmt", "--check", src));
    } else {
      REQUIRE(RUN(1, "fmt", src) && !*output && strstr(errors, "PARSE_DEPTH"));
      REQUIRE(report(1, src, "0 0 0", "PARSE_DEPTH", "deep", "nest"));
    }
  }
  return 1;
}

int main(int argc, char **argv) {
  if (argc > 2) return 2;
  if (argc == 2) compiler = argv[1];
  if (signal(SIGPIPE, SIG_IGN) == SIG_ERR || !mkdtemp(folder)) return 2;
  char log[128], src[128];
  snprintf(log, sizeof log, "%s/cli.txt", folder);
  snprintf(src, sizeof src, "%s/path\"\\test.lang", folder);
  trace = fopen(log, "w");
  if (!trace) return 2;
  int ok = examples() && reports(src) && formatting(src) && limits(src) && wire_tests();
  if (fclose(trace) || !ok) return 1;
  printf("tools: %u CLI calls, 4 examples, canonical syntax, identities and reports checked\n", calls);
  return 0;
}
