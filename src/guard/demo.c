/* Command-line fixtures for the in-process handler. Never reads a terminal. */
#include "guard/guard.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static GuardBytes text(const char *s) {
  GuardBytes b = {s, strlen(s)};
  return b;
}

static GuardRequest request(GuardBytes body) {
  GuardRequest q = {text("POST"), text("/v1/check-guard"), text("text/plain"),
                    body, {NULL, 0}, 0};
  return q;
}

static int approve(Guard *g, GuardRequest *q, MockResult how, char token[GUARD_FIELD]) {
  if (!mock_issue(g, q->body, GUARD_SAMPLE_CENTS, 0, how, token, GUARD_FIELD)) return 0;
  q->signature = text(token);
  q->signatures = 1;
  return 1;
}

static int measure(Guard *g, GuardRequest q) {
  char token[GUARD_FIELD], summary[256];
  GuardReply r;
  if (!guard_handle(g, &q, 0, &r) || r.status != 402 ||
      !approve(g, &q, MOCK_CONFIRM, token) ||
      !guard_handle(g, &q, 0, &r) || r.status != 200 ||
      !guard_handle(g, &q, 0, &r) || r.status != 409) return 0;
  static const struct {
    const char *body;
    MockResult settlement;
    unsigned code;
  } cases[] = {
    {"retarget s t p w", MOCK_CONFIRM, 200},
    {"require g (retarget s t p w)", MOCK_DECLINE, 402},
    {"g", MOCK_CONFIRM, 422},
    {"require g (retarget s t p w)", MOCK_UNKNOWN, 503}
  };
  for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
    q = request(text(cases[i].body));
    if (!approve(g, &q, cases[i].settlement, token) ||
        !guard_handle(g, &q, 0, &r) || r.status != cases[i].code) return 0;
  }
  return guard_totals(&g->meter, summary, sizeof summary) && puts(summary) >= 0;
}

static int run(const char *mode) {
  Guard g;
  if (!guard_init(&g, GUARD_SAMPLE_CENTS)) return 0;
  GuardRequest q = request(text("require g (retarget s t p w)"));
  if (!strcmp(mode, "measure")) return measure(&g, q);

  char input[GUARD_LIMIT + 1], token[GUARD_FIELD], wire[GUARD_HTTP];
  int rejected = 0;
  if (!strcmp(mode, "mock")) {
    if (isatty(STDIN_FILENO)) return 0;
    size_t n = fread(input, 1, sizeof input, stdin);
    if (ferror(stdin)) return 0;
    q.body = (GuardBytes){input, n};
    /* Invalid shapes cannot receive a grant. Show the HTTP refusal. */
    rejected = !approve(&g, &q, MOCK_CONFIRM, token);
  } else if (strcmp(mode, "quote")) {
    return 0;
  }
  GuardReply r;
  if (!guard_handle(&g, &q, 0, &r)) return 0;
  if (rejected && r.status != 400 && r.status != 413) return 0;
  return guard_http(&r, wire, sizeof wire) && fputs(wire, stdout) >= 0;
}

int main(int argc, char **argv) {
  if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) return 2;
  if (argc == 2 && run(argv[1]) && !fflush(stdout)) return 0;
  fputs("usage: guard-demo quote | mock < synthetic-expression.txt | measure\n", stderr);
  return 2;
}
