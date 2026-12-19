/* Transport for the same private rows as test/run-wasm.mjs. In batch
   mode the parent never calls the program. Each child gets a fresh
   session. The compiler also uses the single-row mode before release. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern uint8_t usher_memory[65536];
extern uint64_t usher_run(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

static uint8_t original[65536], result[65536];
static uint64_t words[7], initial, reentered[2];
static unsigned calls, busy, changed;

static uint64_t invoke(void) {
  return usher_run(words[0], words[1], words[2], words[3], words[4]);
}

static uint64_t reply(unsigned slot) {
  if (busy || calls != slot) {
    changed = 1;
    return 0;
  }
  busy = 1;
  calls++;
  if (memcmp(usher_memory, original, sizeof original)) changed = 1;
  memset(usher_memory, 0xcc, sizeof original);
  memset(original, 0xcc, sizeof original);
  reentered[slot] = invoke();
  if (memcmp(usher_memory, original, sizeof original)) changed = 1;
  busy = 0;
  return words[5 + slot];
}

uint64_t usher_current(void) { return reply(0); }

uint64_t usher_events(uint64_t seen) {
  initial = seen;
  return reply(1);
}

static int prepare(char *p) {
  static const char digits[] = "0123456789abcdef";
  for (unsigned i = 0; i < 7; i++) {
    char *end;
    if (*p < '0' || *p > '9') return 0;
    errno = 0;
    uintmax_t n = strtoumax(p, &end, 10);
    if (errno || n > UINT64_MAX || *end != ' ') return 0;
    words[i] = (uint64_t)n;
    p = end + 1;
  }
  if (strlen(p) != 65 || p[64] != '\n' || memcmp(usher_memory, original, sizeof original))
    return 0;
  memset(usher_memory, 0xa5, sizeof original);
  for (unsigned i = 0; i < 32; i++) {
    const char *hi = strchr(digits, p[2 * i]), *lo = strchr(digits, p[2 * i + 1]);
    if (!hi || !lo) return 0;
    if (words[3] < 65536 - i)
      usher_memory[words[3] + i] = (uint8_t)((hi - digits) * 16 + (lo - digits));
  }
  memcpy(original, usher_memory, sizeof original);
  return 1;
}

static int row(char *p) {
  if (!prepare(p)) return 0;
  uint64_t first = invoke();
  memcpy(result, usher_memory, sizeof result);
  busy = 1;
  uint64_t repeat = usher_run(0, 0, 0, 0, 0);
  if (memcmp(usher_memory, result, sizeof result) ||
      memcmp(result + 120, original + 120, sizeof result - 120)) changed = 1;
  printf("%" PRIu64 " %" PRIu64 " %u ", first, repeat, changed);
  for (unsigned i = 0; i < 120; i++) printf("%02x", (unsigned)result[i]);
  if (calls > 0) printf(" c:%" PRIu64, reentered[0]);
  if (calls > 1) printf(" e:%" PRIu64 ":%" PRIu64, initial, reentered[1]);
  putchar('\n');
  return !ferror(stdout) && !fflush(stdout);
}

static int isolated(char *line) {
  pid_t child = fork();
  if (child < 0) return 0;
  if (!child) _exit(row(line) ? 0 : 1);
  int status;
  while (waitpid(child, &status, 0) < 0)
    if (errno != EINTR) return 0;
  return WIFEXITED(status) && !WEXITSTATUS(status);
}

int main(int argc, char **argv) {
  char line[256];
  if (argc == 1) return !(fgets(line, sizeof line, stdin) && row(line) &&
                          fgetc(stdin) == EOF && !ferror(stdin));
  if (argc != 2 || strcmp(argv[1], "batch")) return 2;
  int seen = 0;
  while (fgets(line, sizeof line, stdin)) {
    if (!isolated(line)) return 1;
    seen = 1;
  }
  return !seen || ferror(stdin);
}
