/* One serial, in-process fixture. No listener, wallet or remote facilitator. */
#include "guard/wire.h"
#include "tools/tools.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

extern const unsigned char pins_source[];
extern const size_t pins_source_len;

static int same(GuardBytes b, const char *s) {
  return b.p && b.n == strlen(s) && !memcmp(b.p, s, b.n);
}

/* Accept a single expression. In particular there is no way to write
   a declaration type, introduce a string or start a comment. */
static int candidate(GuardBytes b) {
  if (!b.p || !b.n || b.n > GUARD_LIMIT) return 0;
  int has_token = 0;
  for (size_t i = 0; i < b.n; i++) {
    unsigned char c = (unsigned char)b.p[i];
    if (!c) return 0;
    if (strchr(" \t\r\n", c)) continue;
    if (!(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z') &&
        !(c >= '0' && c <= '9') && !strchr("_?()=>", c)) return 0;
    has_token = 1;
  }
  return has_token;
}

int guard_init(Guard *g, unsigned cents) {
  if (!g) return 0;
  *g = (Guard){0};
  if (cents < 1 || cents > 20) return 0;
  g->cents = cents;
  return 1;
}

static void consume(Guard *g) {
  memset(g->candidate, 0, sizeof g->candidate);
  g->length = 0;
  g->state = CLOSED;
}

static int expired(const Guard *g, uint64_t now) {
  return now >= g->issued && now - g->issued >= MOCK_SECONDS;
}

int mock_issue(Guard *g, GuardBytes body, unsigned agreed_cents, uint64_t now,
               MockResult result, char *token, size_t cap) {
  /* Process-wide serials distinguish even two simultaneous local ledgers.
     This driver is single threaded. The serial is public and predictable. */
  static unsigned last;
  if (!g || !token || last == UINT_MAX || agreed_cents != g->cents ||
      !candidate(body) || g->state == FROZEN || g->meter.requests >= GUARD_TRAFFIC_CAP ||
      (result != MOCK_CONFIRM && result != MOCK_DECLINE && result != MOCK_UNKNOWN)) return 0;
  if (g->state == APPROVED && g->agreed_cents == g->cents && !expired(g, now)) return 0;
  if (!mock_field(g->cents, last + 1, token, cap)) return 0;
  consume(g);
  memcpy(g->candidate, body.p, body.n);
  g->length = body.n;
  g->issued = now;
  g->agreed_cents = agreed_cents;
  g->settlement = result;
  g->serial = ++last;
  g->state = APPROVED;
  return 1;
}

typedef enum { VERDICT, BAD_CANDIDATE, UNAVAILABLE } CheckResult;

static CheckResult check(GuardBytes body, GuardReply *prepared) {
  /* Embed the checked fourth example. Only replace its guardedMove body. */
  static const char slot[] = "require g (retarget s t p w)";
  const char *base = (const char *)pins_source;
  const char *start = strstr(base, slot);
  char source[2048];
  if (!start || strstr(start + 1, slot) || pins_source_len > sizeof source - GUARD_LIMIT - 1)
    return UNAVAILABLE;
  size_t prefix = (size_t)(start - base), suffix = prefix + sizeof slot - 1;
  if (suffix > pins_source_len || body.n > GUARD_LIMIT) return UNAVAILABLE;
  memcpy(source, base, prefix);
  memcpy(source + prefix, body.p, body.n);
  memcpy(source + prefix + body.n, base + suffix, pins_source_len - suffix);
  size_t n = prefix + body.n + (pins_source_len - suffix);
  source[n] = 0;

  Diag diag;
  Progress counts = {0};
  Arena arena;
  diag_init(&diag);
  arena_init(&arena, ARENA_LIMIT_BYTES);
  int status = check_text(&arena, "candidate", source, n, &counts, &diag);
  int positive = !status && counts.parsed == 8 && counts.typed == 8 && counts.laws == 2;
  int negative = status && counts.parsed == 8 && counts.typed == 7 && counts.laws == 1 &&
                 diag.set && !strcmp(diag.def, "addsPin") && !strcmp(diag.code, "CUBE_TYPE") &&
                 !strcmp(diag.msg, "the inferred type differs from the expected type");
  CheckResult verdict = UNAVAILABLE;
  if (positive || negative) {
    Output out = {prepared->body, sizeof prepared->body - 1, 0, 0};
    check_report(&out, status, &counts, &diag);
    if (!out.failed) {
      prepared->body[out.len] = 0;
      prepared->status = 200;
      verdict = VERDICT;
    }
  } else if (diag.set && strcmp(diag.code, "OOM") && strcmp(diag.code, "CUBE_LIMIT") &&
             strcmp(diag.code, "CHECK_DEPTH") && strcmp(diag.code, "EVAL_FUEL") &&
             strcmp(diag.code, "EVAL_DEPTH") && strcmp(diag.code, "SAFETY_BOUND") &&
             (!strcmp(diag.def, "guardedMove") || !strncmp(diag.code, "PARSE_", 6) ||
              !strncmp(diag.code, "LEX_", 4) ||
              (!strcmp(diag.def, "addsPin") &&
               (!strcmp(diag.code, "CUBE_DIM") || !strcmp(diag.code, "CUBE_FACE") ||
                !strcmp(diag.code, "CUBE_VARIANCE"))))) {
    verdict = BAD_CANDIDATE;
  }
  arena_release(&arena);
  return verdict;
}

static int error_reply(GuardReply *r, unsigned code, const char *error) {
  *r = (GuardReply){0};
  r->status = code;
  int n = snprintf(r->body, sizeof r->body, "{\"error\":\"%s\"}", error);
  return n > 0 && (size_t)n < sizeof r->body;
}

static int route(Guard *g, const GuardRequest *q, uint64_t now, GuardReply *r) {
  if (!same(q->path, "/v1/check-guard")) return error_reply(r, 404, "route");
  if (!same(q->method, "POST")) return error_reply(r, 405, "method");
  if (!same(q->media, "text/plain")) return error_reply(r, 415, "media");
  if (q->body.n > GUARD_LIMIT) return error_reply(r, 413, "size");
  if (!candidate(q->body) || q->signatures > 1 || q->signature.n >= GUARD_FIELD ||
      (q->signature.n && (!q->signature.p || !q->signatures)))
    return error_reply(r, 400, "input");
  if (!q->signatures)
    return g->state == FROZEN ? error_reply(r, 503, "unresolved") : offer(g->cents, 0, r);
  if (g->state == NO_GRANT) return offer(g->cents, 0, r);

  char expected[GUARD_FIELD];
  if (!mock_field(g->agreed_cents, g->serial, expected, sizeof expected)) return 0;
  if (!same(q->signature, expected))
    return g->state == FROZEN ? error_reply(r, 503, "unresolved") : offer(g->cents, 0, r);
  if (g->state != APPROVED) return error_reply(r, 409, "closed");
  if (expired(g, now)) {
    consume(g);
    return offer(g->cents, 0, r);
  }
  if (now < g->issued || g->agreed_cents != g->cents ||
      g->length != q->body.n || memcmp(g->candidate, q->body.p, g->length))
    return offer(g->cents, 0, r);

  /* Reserve exactly once. Neither a failed check nor an uncertain settlement
     may expose the prepared answer or allow this grant to be tried again. */
  consume(g);
  GuardReply prepared = {0};
  switch (check(q->body, &prepared)) {
    case BAD_CANDIDATE: return error_reply(r, 422, "candidate");
    case UNAVAILABLE: return 0;
    case VERDICT: break;
  }
  if (!mock_receipt(g->serial, &prepared)) return 0;
  switch (g->settlement) {
    case MOCK_DECLINE: return offer(g->cents, 1, r);
    case MOCK_UNKNOWN:
      g->state = FROZEN;
      return error_reply(r, 503, "unresolved");
    case MOCK_CONFIRM:
      *r = prepared;
      return 1;
  }
  return 0;
}

int guard_handle(Guard *g, const GuardRequest *q, uint64_t now, GuardReply *r) {
  if (!r) return 0;
  *r = (GuardReply){0};
  if (!g || !q || !g->cents || g->cents > 20) return error_reply(r, 500, "unavailable");
  GuardMeter *m = &g->meter;
  if (m->requests >= GUARD_TRAFFIC_CAP) return error_reply(r, 503, "unavailable");
  int was_frozen = g->state == FROZEN;
  if (!route(g, q, now, r) && !error_reply(r, 500, "unavailable")) return 0;
  m->requests++;
  switch (r->status) {
    case 402: m->payment_required++; break;
    case 503:
      if (was_frozen) m->refused++;
      else m->unresolved++;
      break;
    case 200:
      m->settled++;
      m->mock_cents += g->cents;
      break;
    default: m->refused++; break;
  }
  return 1;
}
