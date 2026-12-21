/* Check the proposal against actual stdio replies and the HTTP fixtures.
   SQLite is used only here, in memory, for JSON checks. */
#include "test.h"
#include "front/front.h"
#include <sqlite3.h>

#define ROOM 32768
#define ROOT "build/check/guard/"
#define OP "$.paths.\"/v1/check-guard\".post"
#define PRICE OP ".\"x-synthetic-payment\""
#define PLAIN OP ".requestBody.content.\"text/plain\""
#define ANSWER(code) OP ".responses.\"" code "\""
#define JSON_BODY ".content.\"application/json\""
#define LOCAL "$._meta.local"
#define SUPPORT "https://github.com/sponsors/MavenRain"

static int file(const char *name, char *buf) {
  FILE *f = fopen(name, "rb");
  CHECK(f);
  size_t n = fread(buf, 1, ROOM, f);
  int ok = !ferror(f) && n < ROOM && !memchr(buf, 0, n);
  CHECK(!fclose(f) && ok);
  buf[n] = 0;
  return 1;
}

static int matches(sqlite3 *db, const char *sql, const char *doc,
                   const char *path, const char *want) {
  sqlite3_stmt *st = NULL;
  int ok = sqlite3_prepare_v2(db, sql, -1, &st, NULL) == SQLITE_OK &&
           sqlite3_bind_text(st, 1, doc, -1, SQLITE_STATIC) == SQLITE_OK &&
           (!path || sqlite3_bind_text(st, 2, path, -1, SQLITE_STATIC) == SQLITE_OK) &&
           sqlite3_step(st) == SQLITE_ROW;
  const unsigned char *value = ok ? sqlite3_column_text(st, 0) : NULL;
  ok = value && (size_t)sqlite3_column_bytes(st, 0) == strlen(want) &&
       !memcmp(value, want, strlen(want));
  return sqlite3_finalize(st) == SQLITE_OK && ok;
}

static int json(sqlite3 *db, const char *doc) {
  return matches(db, "SELECT json_valid(?1) AND NOT EXISTS "
                 "(SELECT 1 FROM json_tree(?1) GROUP BY parent,key HAVING count(*) > 1)",
                 doc, NULL, "1");
}

static int kind(sqlite3 *db, const char *doc, const char *path, const char *type) {
  return matches(db, "SELECT json_type(?1,?2)", doc, path, type);
}

static int field(sqlite3 *db, const char *doc, const char *path, const char *want) {
  const char *type = *want == '{' ? "object" : *want == '[' ? "array" : "text";
  return kind(db, doc, path, type) && matches(db, "SELECT json_extract(?1,?2)", doc, path, want);
}

static int number(sqlite3 *db, const char *doc, const char *path, size_t want) {
  char buf[32];
  int n = snprintf(buf, sizeof buf, "%zu", want);
  return n > 0 && (size_t)n < sizeof buf && kind(db, doc, path, "integer") &&
         matches(db, "SELECT json_extract(?1,?2)", doc, path, buf);
}

static int sponsorship(sqlite3 *db) {
  char buf[ROOM];
  CHECK(file("AGENTS.md", buf) && strstr(buf, SUPPORT));
  CHECK(file(".github/FUNDING.yml", buf) && !strcmp(buf, "github: [MavenRain]\n"));
  CHECK(file("funding.json", buf) && json(db, buf));
  CHECK(field(db, buf, "$.format", "usher-lang-local-funding-proposal-v0"));
  CHECK(field(db, buf, "$.status", "review-only"));
  CHECK(field(db, buf, "$.project", "usher-lang"));
  CHECK(field(db, buf, "$.primary.channel", "GitHub Sponsors"));
  CHECK(field(db, buf, "$.primary.url", SUPPORT));
  CHECK(field(db, buf, "$.primary.audience", "human"));
  CHECK(field(db, buf, "$.agentPayments.status", "local-synthetic-only"));
  CHECK(field(db, buf, "$.agentPayments.operationId", "checkGuard"));
  CHECK(field(db, buf, "$.agentPayments.proposedCurrency", "USD"));
  CHECK(number(db, buf, "$.agentPayments.proposedCents", GUARD_SAMPLE_CENTS));
  CHECK(field(db, buf, "$.agentPayments.rangeCents", "[1,20]"));
  CHECK(field(db, buf, "$.agentPayments.specification", "discovery/openapi.json"));
  CHECK(kind(db, buf, "$.agentPayments.automatic", "false"));
  CHECK(kind(db, buf, "$.agentPayments.committed", "false"));
  CHECK(file("llms.txt", buf) && strstr(buf, SUPPORT) && strstr(buf, "funding.json"));
  CHECK(strstr(buf, "discovery/server.json") && strstr(buf, "discovery/openapi.json"));
  CHECK(strstr(buf, "SKILL.md") && strstr(buf, "USD 0.05") && strstr(buf, "synthetic"));
  const char *guardrail = strstr(buf, "Do not spend, publish or transmit source.");
  const char *section = strstr(buf, "\n## Local tools\n");
  CHECK(guardrail && section && guardrail < section);
  size_t bullets = 0;
  for (const char *p = buf; (p = strstr(p, "\n- [")) != NULL; p += 4) {
    const char *nl = strchr(p + 1, '\n');
    const char *sep = strstr(p + 1, "): ");
    CHECK(sep && (!nl || sep < nl));
    bullets++;
  }
  CHECK(bullets == 9);
  CHECK(file("SKILL.md", buf) && strstr(buf, "make check-guard"));
  CHECK(strstr(buf, "build/guard-demo") && strstr(buf, "addsPin"));
  return 1;
}

static int registry(sqlite3 *db) {
  char entry[ROOM], lines[ROOM];
  CHECK(file("discovery/server.json", entry) && json(db, entry));
  CHECK(field(db, entry, "$.name", "io.github.mavenrain/usher-lang"));
  CHECK(field(db, entry, "$.repository.url", "https://github.com/MavenRain/usher-lang"));
  CHECK(field(db, entry, "$.repository.source", "github"));
  CHECK(field(db, entry, "$.version", "0.0.0-s14"));
  CHECK(field(db, entry, LOCAL ".status", "review-only"));
  CHECK(field(db, entry, LOCAL ".workingDirectory", "repository root"));
  CHECK(field(db, entry, LOCAL ".build", "make build"));
  CHECK(kind(db, entry, LOCAL ".paymentRequired", "false"));
  CHECK(field(db, entry, LOCAL ".input.name", "source"));
  CHECK(field(db, entry, LOCAL ".input.type", "string"));
  CHECK(number(db, entry, LOCAL ".input.maxUtf8Bytes", SOURCE_MAX_BYTES));
  CHECK(field(db, entry, LOCAL ".transport", "stdio"));
  CHECK(field(db, entry, LOCAL ".command", "build/langc"));
  CHECK(field(db, entry, LOCAL ".args", "[\"mcp\"]"));
  CHECK(field(db, entry, LOCAL ".tools", "[\"check\",\"fmt\"]"));
  CHECK(field(db, entry, LOCAL ".protocolVersions", "[\"2025-11-25\",\"2025-06-18\"]"));
  CHECK(matches(db, "SELECT json_type(?1,'$.packages') IS NULL AND "
                    "json_type(?1,'$.remotes') IS NULL", entry, NULL, "1"));
  for (unsigned i = 0; i < 2; i++) {
    CHECK(file(i ? ROOT "older.out" : ROOT "newer.out", lines));
    char *list = strchr(lines, '\n');
    CHECK(list);
    *list++ = 0;
    char *end = strchr(list, '\n');
    CHECK(end && !end[1]);
    *end = 0;
    CHECK(json(db, lines) && json(db, list));
    CHECK(number(db, lines, "$.id", 1) && number(db, list, "$.id", 2));
    CHECK(field(db, lines, "$.result.protocolVersion", i ? "2025-06-18" : "2025-11-25"));
    CHECK(field(db, lines, "$.result.serverInfo", "{\"name\":\"usher-lang\",\"version\":\"S13\"}"));
    CHECK(field(db, entry, LOCAL ".serverInfo", "{\"name\":\"usher-lang\",\"version\":\"S13\"}"));
    CHECK(matches(db, "SELECT json_group_array(json_extract(value,'$.name')) "
                      "FROM json_each(?1,'$.result.tools') WHERE "
                      "json_extract(value,'$.inputSchema.required')='[\"source\"]' AND "
                      "json_extract(value,'$.inputSchema.properties.source.type')='string' AND "
                      "json_type(value,'$.inputSchema.additionalProperties')='false'",
                      list, NULL, "[\"check\",\"fmt\"]"));
    CHECK(matches(db, "SELECT json_array_length(?1,'$.result.tools')", list, NULL, "2"));
  }
  return 1;
}

static int http_file(const char *path, const char *status, const char *header,
                     const char *encoded, const char *body) {
  char content[ROOM], expected[GUARD_HTTP];
  int n = snprintf(expected, sizeof expected,
      "HTTP/1.1 %s\r\nContent-Type: application/json\r\nCache-Control: no-store\r\n"
      "Content-Length: %zu\r\n%s: %s\r\n\r\n%s",
      status, strlen(body), header, encoded, body);
  CHECK(n > 0 && (size_t)n < sizeof expected);
  CHECK(file(path, content) && !strcmp(content, expected));
  return 1;
}

static int api(sqlite3 *db) {
  char doc[ROOM], data[ROOM];
  CHECK(file("discovery/openapi.json", doc) && json(db, doc));
  CHECK(field(db, doc, "$.openapi", "3.1.0"));
  CHECK(field(db, doc, "$.info.version", "0.0.0-s14"));
  CHECK(field(db, doc, "$.servers[0].url", "https://example.invalid"));
  CHECK(matches(db, "SELECT json_array_length(?1,'$.servers')", doc, NULL, "1"));
  CHECK(matches(db, "SELECT count(*) FROM json_each(?1,'$.paths')", doc, NULL, "1"));
  CHECK(matches(db, "SELECT count(*) FROM json_each(?1,?2)", doc, "$.paths.\"/v1/check-guard\"", "1"));
  CHECK(field(db, doc, OP ".operationId", "checkGuard"));
  CHECK(number(db, doc, PRICE ".version", 2));
  CHECK(field(db, doc, PRICE ".currency", "USD"));
  CHECK(number(db, doc, PRICE ".exampleCents", GUARD_SAMPLE_CENTS));
  CHECK(field(db, doc, PRICE ".rangeCents", "[1,20]"));
  CHECK(kind(db, doc, PRICE ".committed", "false"));
  CHECK(kind(db, doc, PRICE ".realPayments", "false"));
  CHECK(matches(db, "SELECT json_array_length(?1,?2)", doc, OP ".parameters", "1"));
  CHECK(field(db, doc, OP ".parameters[0].name", "PAYMENT-SIGNATURE"));
  CHECK(field(db, doc, OP ".parameters[0].in", "header"));
  CHECK(kind(db, doc, OP ".parameters[0].required", "false"));
  CHECK(field(db, doc, OP ".parameters[0].schema.contentEncoding", "base64"));
  CHECK(number(db, doc, OP ".parameters[0].schema.maxLength", GUARD_FIELD - 1));
  CHECK(field(db, doc, OP ".parameters[0].example", payment));
  CHECK(kind(db, doc, OP ".requestBody.required", "true"));
  CHECK(number(db, doc, PLAIN ".schema.minLength", 1));
  CHECK(number(db, doc, PLAIN ".schema.maxLength", GUARD_LIMIT));
  CHECK(field(db, doc, PLAIN ".examples.guarded.value", "require g (retarget s t p w)"));
  CHECK(field(db, doc, PLAIN ".examples.missing.value", "retarget s t p w"));
  CHECK(kind(db, doc, ANSWER("402") ".headers.PAYMENT-REQUIRED.required", "true"));
  CHECK(kind(db, doc, ANSWER("200") ".headers.PAYMENT-RESPONSE.required", "true"));
  CHECK(field(db, doc, ANSWER("405") ".headers.Allow.schema.const", "POST"));
  CHECK(field(db, doc, "$.components.headers.NoStore.schema.const", "no-store"));
  CHECK(field(db, doc, ANSWER("402") JSON_BODY ".schema.$ref", "#/components/schemas/Challenge"));
  CHECK(field(db, doc, ANSWER("200") JSON_BODY ".schema.$ref", "#/components/schemas/Verdict"));
  CHECK(field(db, doc, ANSWER("402") JSON_BODY ".example", terms));
  CHECK(field(db, doc, ANSWER("402") ".headers.PAYMENT-REQUIRED.example", required));
  CHECK(field(db, doc, ANSWER("402") ".headers.PAYMENT-RESPONSE.example", decline));
  CHECK(field(db, doc, ANSWER("200") ".headers.PAYMENT-RESPONSE.example", receipt));
  CHECK(field(db, doc, ANSWER("200") JSON_BODY ".examples.guarded.value", good_report));
  CHECK(field(db, doc, ANSWER("200") JSON_BODY ".examples.missing.value", refused_report));
  CHECK(matches(db, "SELECT count(*) FROM json_each(?1,?2)", doc, OP ".responses", "11"));
  CHECK(matches(db, "SELECT count(*) FROM json_each(?1,?2) WHERE "
                    "json_extract(value,'$.headers.\"Cache-Control\".$ref')="
                    "'#/components/headers/NoStore'", doc, OP ".responses", "11"));
  static const char *const codes[][2] = {
    {"400", "input"}, {"404", "route"}, {"405", "method"}, {"409", "closed"},
    {"413", "size"}, {"415", "media"}, {"422", "candidate"}, {"500", "unavailable"}
  };
  for (size_t i = 0; i < sizeof codes / sizeof codes[0]; i++) {
    char path[192];
    int n = snprintf(path, sizeof path, ANSWER("%s") JSON_BODY ".example.error", codes[i][0]);
    CHECK(n > 0 && (size_t)n < sizeof path);
    CHECK(field(db, doc, path, codes[i][1]));
  }
  CHECK(field(db, doc, ANSWER("503") JSON_BODY ".examples.unresolved.value.error", "unresolved"));
  CHECK(field(db, doc, ANSWER("503") JSON_BODY ".examples.unavailable.value.error", "unavailable"));
  CHECK(field(db, doc,
              "$.components.schemas.Challenge.properties.accepts.items.properties.amount.pattern",
              "^([1-9]|1[0-9]|20)$"));
  CHECK(field(db, doc,
              "$.components.schemas.Challenge.properties.accepts.items.properties.extra.properties.price.pattern",
              "^USD 0\\.(0[1-9]|1[0-9]|20)$"));
  CHECK(kind(db, doc,
             "$.components.schemas.Challenge.properties.accepts.items.properties.extra.properties.simulated.const",
             "true"));
  CHECK(file(ROOT "release.json", data));
  size_t rlen = strlen(data);
  CHECK(rlen > 1 && data[rlen - 1] == '\n' && !memchr(data, '\n', rlen - 1));
  data[rlen - 1] = 0;
  CHECK(json(db, data) && kind(db, data, "$.ok", "true") &&
        number(db, data, "$.counts.parsed", 6) &&
        number(db, data, "$.counts.typed", 6) &&
        number(db, data, "$.counts.laws_discharged", 1) &&
        kind(db, data, "$.diagnostic", "null"));
  CHECK(http_file(ROOT "quote.http", "402 Payment Required", "PAYMENT-REQUIRED", required, terms));
  CHECK(http_file(ROOT "valid.http", "200 OK", "PAYMENT-RESPONSE", receipt, good_report));
  CHECK(http_file(ROOT "missing.http", "200 OK", "PAYMENT-RESPONSE", receipt, refused_report));
  CHECK(file(ROOT "totals.out", data) && strlen(data) == strlen(sample_totals) + 1);
  CHECK(data[strlen(sample_totals)] == '\n' && !strncmp(data, sample_totals, strlen(sample_totals)));
  return 1;
}

int check_discovery(void) {
  sqlite3 *db = NULL;
  int ok = sqlite3_open(":memory:", &db) == SQLITE_OK &&
           sponsorship(db) && registry(db) && api(db);
  return sqlite3_close(db) == SQLITE_OK && ok;
}
