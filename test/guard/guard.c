/* Synthetic only. The expected fields were encoded independently. */
#include "test.h"
#include "guard/wire.h"
#include <limits.h>

const char good_report[] =
  "{\"ok\":true,\"counts\":{\"parsed\":8,\"typed\":8,\"laws_discharged\":2},"
  "\"diagnostic\":null}";

const char refused_report[] =
  "{\"ok\":false,\"counts\":{\"parsed\":8,\"typed\":7,\"laws_discharged\":1},"
  "\"diagnostic\":{\"code\":\"CUBE_TYPE\",\"definition\":\"addsPin\",\"message\":\"the "
  "inferred type differs from the expected type\",\"hint\":\"Check binder types and "
  "the expected result. For a path check both endpoints.\"}}";

const char terms[] =
  "{\"x402Version\":2,\"error\":\"Payment required\","
  "\"resource\":{\"url\":\"https://example.invalid/v1/check-guard\","
  "\"description\":\"Local mock. One addsPin verdict, pass or refusal.\","
  "\"mimeType\":\"application/json\"},\"accepts\":[{\"scheme\":\"exact\","
  "\"network\":\"fixture:local\",\"amount\":\"5\",\"asset\":\"mock-usd-cent\","
  "\"payTo\":\"fixture-only\",\"maxTimeoutSeconds\":60,\"extra\":{\"price\":\"USD 0.05\","
  "\"simulated\":true}}]}";

const char sample_totals[] =
  "{\"scope\":\"synthetic\",\"requests\":7,\"paymentRequired\":2,\"refused\":2,"
  "\"unresolved\":1,\"settled\":2,\"mockCents\":10}";

const char required[] =
  "eyJ4NDAyVmVyc2lvbiI6MiwiZXJyb3IiOiJQYXltZW50IHJlcXVpcmVkIiwicmVzb3VyY2Ui"
  "OnsidXJsIjoiaHR0cHM6Ly9leGFtcGxlLmludmFsaWQvdjEvY2hlY2stZ3VhcmQiLCJkZXNj"
  "cmlwdGlvbiI6IkxvY2FsIG1vY2suIE9uZSBhZGRzUGluIHZlcmRpY3QsIHBhc3Mgb3IgcmVm"
  "dXNhbC4iLCJtaW1lVHlwZSI6ImFwcGxpY2F0aW9uL2pzb24ifSwiYWNjZXB0cyI6W3sic2No"
  "ZW1lIjoiZXhhY3QiLCJuZXR3b3JrIjoiZml4dHVyZTpsb2NhbCIsImFtb3VudCI6IjUiLCJh"
  "c3NldCI6Im1vY2stdXNkLWNlbnQiLCJwYXlUbyI6ImZpeHR1cmUtb25seSIsIm1heFRpbWVv"
  "dXRTZWNvbmRzIjo2MCwiZXh0cmEiOnsicHJpY2UiOiJVU0QgMC4wNSIsInNpbXVsYXRlZCI6"
  "dHJ1ZX19XX0=";

const char payment[] =
  "eyJ4NDAyVmVyc2lvbiI6MiwicmVzb3VyY2UiOnsidXJsIjoiaHR0cHM6Ly9leGFtcGxlLmlu"
  "dmFsaWQvdjEvY2hlY2stZ3VhcmQiLCJkZXNjcmlwdGlvbiI6IkxvY2FsIG1vY2suIE9uZSBh"
  "ZGRzUGluIHZlcmRpY3QsIHBhc3Mgb3IgcmVmdXNhbC4iLCJtaW1lVHlwZSI6ImFwcGxpY2F0"
  "aW9uL2pzb24ifSwiYWNjZXB0ZWQiOnsic2NoZW1lIjoiZXhhY3QiLCJuZXR3b3JrIjoiZml4"
  "dHVyZTpsb2NhbCIsImFtb3VudCI6IjUiLCJhc3NldCI6Im1vY2stdXNkLWNlbnQiLCJwYXlU"
  "byI6ImZpeHR1cmUtb25seSIsIm1heFRpbWVvdXRTZWNvbmRzIjo2MCwiZXh0cmEiOnsicHJp"
  "Y2UiOiJVU0QgMC4wNSIsInNpbXVsYXRlZCI6dHJ1ZX19LCJwYXlsb2FkIjp7ImZpeHR1cmUi"
  "OiIxIn19";

const char receipt[] =
  "eyJzdWNjZXNzIjp0cnVlLCJ0cmFuc2FjdGlvbiI6Im1vY2stMSIsIm5ldHdvcmsiOiJmaXh0"
  "dXJlOmxvY2FsIn0=";

const char decline[] =
  "eyJzdWNjZXNzIjpmYWxzZSwiZXJyb3JSZWFzb24iOiJmaXh0dXJlX2RlY2xpbmVkIiwidHJh"
  "bnNhY3Rpb24iOiIiLCJuZXR3b3JrIjoiZml4dHVyZTpsb2NhbCJ9";

static const char right[] = "require g (retarget s t p w)";
static const char wrong[] = "retarget s t p w";

static GuardBytes text(const char *s) {
  GuardBytes b = {s, strlen(s)};
  return b;
}

static GuardRequest request(const char *body) {
  GuardRequest q = {text("POST"), text("/v1/check-guard"), text("text/plain"),
                    text(body), {NULL, 0}, 0};
  return q;
}

static int issue(Guard *g, GuardRequest *q, unsigned cents, uint64_t now,
                 MockResult result, char token[GUARD_FIELD]) {
  CHECK(mock_issue(g, q->body, cents, now, result, token, GUARD_FIELD));
  q->signature = text(token);
  q->signatures = 1;
  return 1;
}

static int reply(Guard *g, GuardRequest q, uint64_t now, unsigned code, const char *body) {
  GuardReply r;
  char wire[GUARD_HTTP];
  memset(&r, 0x55, sizeof r);
  CHECK(guard_handle(g, &q, now, &r));
  CHECK(r.status == code && !strcmp(r.body, body));
  CHECK((r.required[0] != 0) == (code == 402));
  CHECK((r.receipt[0] != 0) == (code == 200));
  CHECK(guard_http(&r, wire, sizeof wire));
  CHECK((strstr(wire, "\r\nAllow: POST\r\n") != NULL) == (code == 405));
  CHECK((strstr(wire, "\r\nPAYMENT-REQUIRED: ") != NULL) == (code == 402));
  CHECK((strstr(wire, "\r\nPAYMENT-RESPONSE: ") != NULL) == (r.receipt[0] != 0));
  if (code != 200) CHECK(!strstr(r.body, "diagnostic") && !strstr(r.body, "counts"));
  return 1;
}

/* First receipt and token, two API calls, one paid verdict. */
static int exchange(void) {
  Guard g;
  GuardReply r;
  GuardRequest q = request(right);
  char token[GUARD_FIELD], wire[GUARD_HTTP], small[4];
  CHECK(guard_init(&g, 5));
  CHECK(guard_handle(&g, &q, 10, &r));
  CHECK(r.status == 402 && !strcmp(r.body, terms) && !r.receipt[0]);
  CHECK(!strcmp(r.required, required));
  CHECK(guard_http(&r, wire, sizeof wire));
  CHECK(!strncmp(wire, "HTTP/1.1 402 Payment Required\r\n", 31));
  CHECK(strstr(wire, "\r\nPAYMENT-REQUIRED: ") && strstr(wire, required));
  CHECK(strstr(wire, "\r\nCache-Control: no-store\r\n"));
  CHECK(!guard_http(&r, small, sizeof small));
  CHECK(issue(&g, &q, 5, 10, MOCK_CONFIRM, token));
  CHECK(!strcmp(token, payment));
  CHECK(guard_handle(&g, &q, 10, &r));
  CHECK(r.status == 200 && !strcmp(r.body, good_report));
  CHECK(!r.required[0] && !strcmp(r.receipt, receipt));
  CHECK(guard_http(&r, wire, sizeof wire));
  CHECK(strstr(wire, "\r\nPAYMENT-RESPONSE: ") && strstr(wire, receipt));
  CHECK(!strstr(wire, token) && !strstr(wire, right));
  CHECK(g.meter.settled == 1 && g.meter.mock_cents == 5);
  CHECK(reply(&g, q, 11, 409, "{\"error\":\"closed\"}"));
  q = request(wrong);
  CHECK(issue(&g, &q, 5, 11, MOCK_CONFIRM, token));
  CHECK(reply(&g, q, 11, 200, refused_report));
  q = request(right);
  CHECK(issue(&g, &q, 5, 12, MOCK_DECLINE, token));
  CHECK(guard_handle(&g, &q, 12, &r));
  CHECK(r.status == 402 && !strcmp(r.required, required) && !strcmp(r.body, terms));
  CHECK(!strcmp(r.receipt, decline));
  CHECK(guard_http(&r, wire, sizeof wire));
  CHECK(strstr(wire, "\r\nPAYMENT-REQUIRED: ") && strstr(wire, required));
  CHECK(strstr(wire, "\r\nPAYMENT-RESPONSE: ") && strstr(wire, decline));
  CHECK(!strstr(wire, token) && !strstr(wire, "diagnostic"));
  q = request("g");
  CHECK(issue(&g, &q, 5, 13, MOCK_CONFIRM, token));
  CHECK(reply(&g, q, 13, 422, "{\"error\":\"candidate\"}"));
  q = request(right);
  CHECK(issue(&g, &q, 5, 14, MOCK_UNKNOWN, token));
  CHECK(reply(&g, q, 14, 503, "{\"error\":\"unresolved\"}"));
  CHECK(!guard_totals(&g.meter, small, sizeof small));
  CHECK(guard_totals(&g.meter, wire, sizeof wire) && !strcmp(wire, sample_totals));
  CHECK(reply(&g, q, 15, 409, "{\"error\":\"closed\"}"));
  CHECK(!mock_issue(&g, q.body, 5, 15, MOCK_CONFIRM, token, sizeof token));
  CHECK(reply(&g, request(right), 15, 503, "{\"error\":\"unresolved\"}"));
  GuardRequest bad = request(right);
  bad.signature = text("bad");
  bad.signatures = 1;
  CHECK(reply(&g, bad, 15, 503, "{\"error\":\"unresolved\"}"));
  CHECK(g.meter.payment_required == 2 && g.meter.refused == 5 &&
        g.meter.unresolved == 1 && g.meter.settled == 2 &&
        g.meter.requests == 10 && g.meter.mock_cents == 10);
  return 1;
}

static int binding(void) {
  Guard a, b;
  GuardRequest q = request(right), other = request(right), malformed;
  char token[GUARD_FIELD], next[GUARD_FIELD], small[2];
  CHECK(guard_init(&a, 5) && guard_init(&b, 5));
  q.signature = text(payment);
  q.signatures = 1;
  CHECK(reply(&a, q, 10, 402, terms)); /* Well-formed, but no local approval. */
  CHECK(!mock_issue(&a, q.body, 6, 10, MOCK_CONFIRM, token, sizeof token));
  CHECK(!mock_issue(&a, q.body, 5, 10, MOCK_CONFIRM, small, sizeof small));
  CHECK(issue(&a, &q, 5, 10, MOCK_CONFIRM, token));
  CHECK(!mock_issue(&a, q.body, 5, 10, MOCK_CONFIRM, next, sizeof next));
  CHECK(issue(&b, &other, 5, 10, MOCK_CONFIRM, next));
  CHECK(reply(&b, q, 10, 402, terms));
  CHECK(reply(&a, other, 10, 402, terms));
  malformed = q;
  malformed.body = text("require g (retarget s t p w)\n");
  CHECK(reply(&a, malformed, 10, 402, terms));
  malformed.body = text(wrong);
  CHECK(reply(&a, malformed, 10, 402, terms));
  malformed = q;
  malformed.signature.n--;
  CHECK(reply(&a, malformed, 10, 402, terms));
  malformed = q;
  malformed.signatures = 2;
  CHECK(reply(&a, malformed, 10, 400, "{\"error\":\"input\"}"));
  malformed = q;
  malformed.signature.n = SIZE_MAX;
  CHECK(reply(&a, malformed, 10, 400, "{\"error\":\"input\"}"));
  char wide[GUARD_FIELD];
  memset(wide, 'A', sizeof wide);
  malformed = q;
  malformed.signature = (GuardBytes){wide, GUARD_FIELD};
  CHECK(reply(&a, malformed, 10, 400, "{\"error\":\"input\"}"));
  malformed.signature = (GuardBytes){wide, GUARD_FIELD - 1};
  CHECK(reply(&a, malformed, 10, 402, terms));
  malformed.signature = (GuardBytes){NULL, 1};
  CHECK(reply(&a, malformed, 10, 400, "{\"error\":\"input\"}"));
  malformed = q;
  malformed.signatures = 0;
  CHECK(reply(&a, malformed, 10, 400, "{\"error\":\"input\"}"));
  /* Change one byte at each position. The price cases also cover padding. */
  for (size_t i = 0; i < q.signature.n; i++) {
    char original = token[i];
    token[i] = original == 'A' ? 'B' : 'A';
    CHECK(reply(&a, q, 10, 402, terms));
    token[i] = original;
  }
  CHECK(a.meter.settled == 0 && b.meter.settled == 0);
  CHECK(reply(&a, q, 9, 402, terms));
  CHECK(reply(&a, q, 69, 200, good_report));
  CHECK(reply(&b, other, 70, 402, terms));
  CHECK(!b.meter.settled);
  CHECK(b.state == CLOSED && !b.length && !b.candidate[0] && b.agreed_cents == 5);
  CHECK(reply(&b, other, 69, 409, "{\"error\":\"closed\"}"));
  CHECK(reply(&b, other, 70, 409, "{\"error\":\"closed\"}"));
  Guard c;
  GuardRequest stale = request(right), fresh;
  char stale_tok[GUARD_FIELD], fresh_tok[GUARD_FIELD];
  CHECK(guard_init(&c, 5));
  CHECK(issue(&c, &stale, 5, 10, MOCK_CONFIRM, stale_tok));
  CHECK(!mock_issue(&c, stale.body, 5, 69, MOCK_CONFIRM, fresh_tok, sizeof fresh_tok));
  fresh = request(right);
  CHECK(issue(&c, &fresh, 5, 70, MOCK_CONFIRM, fresh_tok));
  CHECK(reply(&c, stale, 70, 402, terms));
  CHECK(reply(&c, fresh, 70, 200, good_report));
  CHECK(issue(&b, &other, 5, UINT64_MAX - 59, MOCK_CONFIRM, next));
  CHECK(reply(&b, other, UINT64_MAX, 200, good_report));
  CHECK(a.meter.mock_cents == 5 && b.meter.mock_cents == 5 && c.meter.mock_cents == 5);
  return 1;
}

static int terms_changed(void) {
  Guard g, h, k;
  GuardRequest q = request(right), changed, stale;
  char token[GUARD_FIELD], other[GUARD_FIELD], next[GUARD_FIELD];
  GuardReply r;
  CHECK(guard_init(&g, 5));
  CHECK(issue(&g, &q, 5, 0, MOCK_CONFIRM, token));
  /* Editing both the current fee and the public field cannot reprice a grant. */
  g.cents = 6;
  CHECK(mock_field(6, g.serial, other, sizeof other));
  changed = q;
  changed.signature = text(other);
  CHECK(guard_handle(&g, &changed, 1, &r));
  CHECK(r.status == 402 && strstr(r.body, "USD 0.06") && !r.receipt[0]);
  CHECK(guard_handle(&g, &q, 1, &r));
  CHECK(r.status == 402 && strstr(r.body, "USD 0.06") && !r.receipt[0]);
  CHECK(!g.meter.settled && !g.meter.mock_cents);
  g.cents = 5;
  CHECK(reply(&g, q, 2, 200, good_report));
  CHECK(g.meter.settled == 1 && g.meter.mock_cents == 5);
  /* Replay of a closed grant stays 409 after repricing; unissued fields get 402. */
  g.cents = 6;
  CHECK(reply(&g, q, 3, 409, "{\"error\":\"closed\"}"));
  CHECK(guard_handle(&g, &changed, 3, &r));
  CHECK(r.status == 402 && strstr(r.body, "USD 0.06") && !r.receipt[0]);
  /* Expiry after repricing closes only on the issued field, never an unissued one. */
  CHECK(guard_init(&h, 5));
  stale = request(right);
  CHECK(issue(&h, &stale, 5, 0, MOCK_CONFIRM, token));
  h.cents = 6;
  CHECK(mock_field(6, h.serial, other, sizeof other));
  changed = stale;
  changed.signature = text(other);
  CHECK(guard_handle(&h, &changed, 60, &r));
  CHECK(r.status == 402 && strstr(r.body, "USD 0.06") && !r.receipt[0]);
  CHECK(h.state == APPROVED && h.length == stale.body.n);
  CHECK(guard_handle(&h, &stale, 60, &r));
  CHECK(r.status == 402 && strstr(r.body, "USD 0.06") && !r.receipt[0]);
  CHECK(h.state == CLOSED && !h.length && !h.candidate[0]);
  CHECK(reply(&h, stale, 60, 409, "{\"error\":\"closed\"}"));
  /* Repricing while approved permits a new approval at the new fee before expiry. */
  CHECK(guard_init(&k, 5));
  stale = request(right);
  CHECK(issue(&k, &stale, 5, 0, MOCK_CONFIRM, token));
  k.cents = 6;
  changed = request(right);
  CHECK(issue(&k, &changed, 6, 1, MOCK_CONFIRM, next));
  CHECK(guard_handle(&k, &stale, 1, &r));
  CHECK(r.status == 402 && strstr(r.body, "USD 0.06") && !r.receipt[0]);
  CHECK(reply(&k, changed, 1, 200, good_report));
  CHECK(k.meter.settled == 1 && k.meter.mock_cents == 6);
  return 1;
}

static int boundaries(void) {
  const char *bad[] = {"", " \t\r\n", "-- drop", "x := y", "\"quoted\"", "a/b", "\x80",
                       "x\n\ndef addsPin : Proof Unit := unit", "x; y", "a#b"};
  Guard g;
  char token[GUARD_FIELD], padded[GUARD_LIMIT + 1];
  GuardRequest q = request(right);
  CHECK(guard_init(&g, 5));
  CHECK(issue(&g, &q, 5, 0, MOCK_CONFIRM, token));
  GuardRequest m = q;
  m.path = text("/v1/check-guard?x");
  CHECK(reply(&g, m, 0, 404, "{\"error\":\"route\"}"));
  m = q;
  m.method = text("GET");
  CHECK(reply(&g, m, 0, 405, "{\"error\":\"method\"}"));
  m = q;
  m.media = text("application/json");
  CHECK(reply(&g, m, 0, 415, "{\"error\":\"media\"}"));
  m = q;
  for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
    m.body = text(bad[i]);
    CHECK(reply(&g, m, 0, 400, "{\"error\":\"input\"}"));
  }
  m.body = (GuardBytes){"x\0y", 3};
  CHECK(reply(&g, m, 0, 400, "{\"error\":\"input\"}"));
  m.body = (GuardBytes){NULL, 1};
  CHECK(reply(&g, m, 0, 400, "{\"error\":\"input\"}"));
  memset(padded, ' ', sizeof padded);
  memcpy(padded, right, strlen(right));
  m.body = (GuardBytes){padded, sizeof padded};
  CHECK(reply(&g, m, 0, 413, "{\"error\":\"size\"}"));
  m.body.n = SIZE_MAX;
  CHECK(reply(&g, m, 0, 413, "{\"error\":\"size\"}"));
  CHECK(!g.meter.settled && reply(&g, q, 0, 200, good_report));
  m.body.n = GUARD_LIMIT;
  CHECK(issue(&g, &m, 5, 0, MOCK_CONFIRM, token));
  CHECK(reply(&g, m, 0, 200, good_report));
  m.body = text("badPrivateName");
  CHECK(issue(&g, &m, 5, 0, MOCK_CONFIRM, token));
  CHECK(reply(&g, m, 0, 422, "{\"error\":\"candidate\"}"));
  CHECK(reply(&g, m, 0, 409, "{\"error\":\"closed\"}"));
  /* Non-generated dimension selection deferred into addsPin is a bad candidate. */
  m.body = text("either (fun a => require g (retarget s t p w)) "
                "(fun b => require g (retarget s t p w)) "
                "(transport (fun i => Sum (snd (flagIf (natEq 0 (snd (fst s))) "
                "(pair (flagIf (natEq 0 (snd (fst s))) i one) Unit) "
                "(pair zero Unit))) Flag) (inr flagYes))");
  CHECK(issue(&g, &m, 5, 0, MOCK_CONFIRM, token));
  CHECK(reply(&g, m, 0, 422, "{\"error\":\"candidate\"}"));
  CHECK(reply(&g, m, 0, 409, "{\"error\":\"closed\"}"));
  /* The checker stops at 33 arguments with CUBE_LIMIT. No verdict is due. */
  char over[1 + 2 * 33] = {'w'};
  for (size_t i = 1; i < sizeof over; i += 2) memcpy(over + i, " w", 2);
  m.body = (GuardBytes){over, sizeof over};
  CHECK(issue(&g, &m, 5, 0, MOCK_CONFIRM, token));
  CHECK(reply(&g, m, 0, 500, "{\"error\":\"unavailable\"}"));
  CHECK(reply(&g, m, 0, 409, "{\"error\":\"closed\"}"));
  CHECK(g.meter.settled == 2 && g.meter.mock_cents == 10);
  CHECK(guard_totals(&g.meter, padded, sizeof padded));
  CHECK(!strstr(padded, "badPrivateName") && !strstr(padded, "addsPin"));
  return 1;
}

static int prices(void) {
  Guard g;
  GuardReply r;
  GuardRequest q = request(right);
  char token[GUARD_FIELD], price[32], amount[32];
  int seen[3] = {0};
  CHECK(!guard_init(&g, 0) && !guard_init(&g, 21) && !guard_init(&g, UINT_MAX));
  CHECK(!mock_issue(&g, q.body, 0, 0, MOCK_CONFIRM, token, sizeof token));
  CHECK(reply(&g, q, 0, 500, "{\"error\":\"unavailable\"}"));
  for (unsigned i = 1; i <= 20; i++) {
    q = request(i % 2 ? "require g (transport (fun i => Ticket (at p i)) w)"
                      : "require g (require g (retarget s t p w))");
    CHECK(guard_init(&g, i));
    CHECK(guard_handle(&g, &q, 1, &r) && r.status == 402);
    CHECK(snprintf(price, sizeof price, "\"price\":\"USD 0.%02u\"", i) > 0);
    CHECK(snprintf(amount, sizeof amount, "\"amount\":\"%u\"", i) > 0);
    CHECK(strstr(r.body, price) && strstr(r.body, amount));
    CHECK(issue(&g, &q, i, 1, MOCK_CONFIRM, token));
    /* Serial and price widths vary. Each trailing '=' must match too. */
    size_t end = strcspn(token, "=");
    size_t padding = q.signature.n - end;
    CHECK(padding <= 2);
    seen[padding] = 1;
    for (size_t j = end; j < q.signature.n; j++) {
      CHECK(token[j] == '=');
      token[j] = 'A';
      CHECK(reply(&g, q, 1, 402, r.body));
      token[j] = '=';
    }
    CHECK(!g.meter.settled && !g.meter.mock_cents);
    CHECK(reply(&g, q, 1, 200, i % 2 ? good_report : refused_report));
    CHECK(g.meter.settled == 1 && g.meter.mock_cents == i);
    CHECK(reply(&g, q, 1, 409, "{\"error\":\"closed\"}"));
    CHECK(g.meter.mock_cents == i);
  }
  CHECK(seen[1] && seen[2]);
  CHECK(guard_init(&g, 5));
  g.meter.requests = GUARD_TRAFFIC_CAP - 1;
  g.meter.refused = GUARD_TRAFFIC_CAP - 1;
  q = request(right);
  CHECK(issue(&g, &q, 5, 1, MOCK_CONFIRM, token));
  CHECK(reply(&g, request(right), 1, 402, terms));
  CHECK(reply(&g, q, 1, 503, "{\"error\":\"unavailable\"}"));
  CHECK(!mock_issue(&g, q.body, 5, 1 + MOCK_SECONDS, MOCK_CONFIRM, token, sizeof token));
  CHECK(g.meter.requests == GUARD_TRAFFIC_CAP && g.meter.payment_required == 1 &&
        g.meter.refused == GUARD_TRAFFIC_CAP - 1 && !g.meter.unresolved &&
        !g.meter.settled && !g.meter.mock_cents);
  return 1;
}

int main(void) {
  if (!exchange() || !binding() || !boundaries() || !prices() || !terms_changed()) return 1;
  puts("guard: terms, binding, expiry, replay, refusals, settlement and synthetic totals checked");
  if (!check_discovery()) return 1;
  puts("guard: discovery, both MCP versions, OpenAPI and local HTTP examples agree");
  return 0;
}
