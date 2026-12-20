/* Keep both pipes open between calls. Each response must arrive before
   the next request. SQLite checks the reply independently of the server. */
#define _POSIX_C_SOURCE 200809L
#include "test.h"
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <unistd.h>

#define REQUEST "{\"jsonrpc\":\"2.0\",\"id\":"
#define PING REQUEST "7,\"method\":\"ping\"}"
#define LIST REQUEST "8,\"method\":\"tools/list\"}"
#define INIT REQUEST "1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":"
#define INFO ",\"clientInfo\":{\"name\":\"test\",\"version\":\"1\"},\"capabilities\":{}}}"
#define CALL REQUEST "2,\"method\":\"tools/call\",\"params\":{\"name\":"
#define CHECK CALL "\"check\",\"arguments\":{\"source\":\""
#define FMT CALL "\"fmt\",\"arguments\":{\"source\":\""
#define END "\"}}}"
#define ROOT "SELECT json_valid(?1) AND json_extract(?1,'$.jsonrpc')='2.0' AND "
#define RESULT ROOT "json_type(?1,'$.result')='object' AND "
#define TEXT "json_extract(?1,'$.result.content[0].text')"
#define PONG "SELECT json_extract(?1,'$.result')='{}'"

static FILE *input, *requests, *replies;
static int output;
static unsigned responses;
static char answer[6 * 1048576 + 256];

static int send_bytes(const char *s, size_t n) {
  return fwrite(s, 1, n, requests) == n && fwrite(s, 1, n, input) == n;
}

static int send_line(const char *s) {
  return send_bytes(s, strlen(s)) && send_bytes("\n", 1) && !fflush(input);
}

static int receive(void) {
  size_t used = 0;
  while (used < sizeof answer - 1) {
    struct pollfd wait = {output, POLLIN, 0};
    int ready;
    do { ready = poll(&wait, 1, 30000); } while (ready < 0 && errno == EINTR);
    REQUIRE(ready == 1);
    ssize_t n = read(output, answer + used, sizeof answer - used - 1);
    if (n < 0 && errno == EINTR) continue;
    REQUIRE(n > 0);
    int complete = memchr(answer + used, '\n', (size_t)n) != NULL;
    used += (size_t)n;
    if (complete) {
      answer[used] = 0;
      REQUIRE(fwrite(answer, 1, used, replies) == used);
      REQUIRE(!memchr(answer, 0, used) && strchr(answer, '\n') == answer + used - 1);
      responses++;
      return 1;
    }
  }
  return 0;
}

static int response(const char *id, int code) {
  REQUIRE(receive());
  REQUIRE(json_test(answer, ROOT "json_type(?1,'$.id') IS NOT NULL AND "
                    "json_quote(json_extract(?1,'$.id'))=?2", id));
  if (!code) return json_test(answer, RESULT "json_type(?1,'$.error') IS NULL", NULL);
  char expected[32];
  snprintf(expected, sizeof expected, "%d", code);
  return json_test(answer, "SELECT json_type(?1,'$.result') IS NULL AND "
    "json_type(?1,'$.error')='object' AND json_type(?1,'$.error.code')='integer' AND "
    "CAST(json_extract(?1,'$.error.code') AS TEXT)=?2 AND "
    "json_type(?1,'$.error.message')='text' AND "
    "length(json_extract(?1,'$.error.message'))>0", expected);
}

static int reply(const char *request, const char *id, int code) {
  return send_line(request) && response(id, code);
}

static int handshake(void) {
  REQUIRE(reply(LIST, "8", -32002));
  REQUIRE(reply(REQUEST "8,\"method\":\"tools/list\",\"params\":[]}", "8", -32002));
  REQUIRE(reply(REQUEST "3,\"method\":\"initialize\",\"params\":{}}", "3", -32602));
  REQUIRE(reply(INIT "\"2025-06-18\"" INFO "\r", "1", 0));
  REQUIRE(json_test(answer, RESULT "json_extract(?1,'$.result.protocolVersion')='2025-06-18' AND "
      "json_type(?1,'$.result.capabilities.tools')='object' AND "
      "json_extract(?1,'$.result.serverInfo.name')='usher-lang'", NULL));
  REQUIRE(reply(LIST, "8", -32002));
  REQUIRE(send_line("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}"));
  REQUIRE(reply(INIT "\"2025-06-18\"" INFO, "1", -32600));
  REQUIRE(reply(REQUEST "1,\"method\":\"initialize\",\"params\":[]}", "1", -32600));
  REQUIRE(reply(LIST, "8", 0));
  REQUIRE(json_test(answer, RESULT "json_array_length(?1,'$.result.tools')=2 AND "
    "json_extract(?1,'$.result.tools[0].name')='check' AND json_extract(?1,'$.result.tools[1].name')='fmt' AND "
    "(SELECT count(*) FROM json_each(?1,'$.result.tools') "
    "WHERE json_extract(value,'$.inputSchema.properties.source.type')='string' AND "
    "json_extract(value,'$.inputSchema.required[0]')='source' AND "
    "json_type(value,'$.inputSchema.additionalProperties')='false')=2", NULL));
  return 1;
}

static int operations(void) {
  REQUIRE(reply(CHECK "def x : Eq Nat 2 2 := refl" END, "2", 0));
  REQUIRE(json_test(answer, RESULT "json_type(?1,'$.result.isError')='false' AND "
    "json_extract(" TEXT ",'$.ok')=1 AND json_extract(" TEXT ",'$.counts.laws_discharged')=1", NULL));
  REQUIRE(reply(CHECK "def ok1 : Nat := 2\\ndef bad : Nat := absent" END, "2", 0));
  REQUIRE(json_test(answer, RESULT "json_type(?1,'$.result.isError')='true' AND "
    "json_extract(" TEXT ",'$.counts.typed')=1 AND json_extract(" TEXT ",'$.diagnostic.code')='NAME_UNKNOWN' "
    "AND json_extract(" TEXT ",'$.diagnostic.definition')='bad'", NULL));
  REQUIRE(reply(FMT "def bad:Nat:=absent" END, "2", 0));
  REQUIRE(json_test(answer, RESULT TEXT "=?2 AND json_type(?1,'$.result.isError')='false'",
                    "def bad : Nat := absent\n"));
  REQUIRE(reply(FMT "def unfinished : Nat :=" END, "2", 0));
  REQUIRE(json_test(answer, RESULT "json_type(?1,'$.result.isError')='true' AND "
                    "instr(" TEXT ",'PARSE_EXPECT: unfinished')>0", NULL));
  REQUIRE(reply(FMT "-- \\ud834\\udd1e\\n def v:=02" END, "2", 0));
  REQUIRE(json_test(answer, RESULT TEXT "=?2 AND json_type(?1,'$.result.isError')='false'",
                    "-- \360\235\204\236\ndef v := 2\n"));
  REQUIRE(reply(CHECK "-- \\u0000\\ndef b : Nat := 2" END, "2", 0));
  REQUIRE(json_test(answer, RESULT "json_type(?1,'$.result.isError')='false' AND "
    "json_type(" TEXT ",'$.ok')='true' AND json_extract(" TEXT ",'$.counts.typed')=1", NULL));
  REQUIRE(reply(CHECK "def n := 1\\u0000" END, "2", 0));
  REQUIRE(json_test(answer, RESULT "json_type(?1,'$.result.isError')='true' AND "
    "json_type(" TEXT ",'$.ok')='false' AND json_extract(" TEXT ",'$.diagnostic.code')='LEX_CHAR'", NULL));
  REQUIRE(reply(CALL "\"eval\",\"arguments\":{}}}", "2", -32602));
  REQUIRE(reply(CALL "\"fmt\\u0000\",\"arguments\":{\"source\":\"\"}}}", "2", -32602));
  REQUIRE(reply(CALL "\"check\",\"arguments\":{\"source\":1}}}", "2", -32602));
  REQUIRE(reply(CALL "\"check\",\"arguments\":{\"path\":\"x\"}}}", "2", -32602));
  REQUIRE(reply(CALL "\"fmt\",\"arguments\":{\"source\":\"\",\"db\":\"x\"}}}", "2", -32602));
  return 1;
}

static int malformed(void) {
  const char *bad[] = {"", "{", "{\"x\":1,}", "{\"x\":[0,]}", "01", "1.", "1e+",
    "\"\\x\"", "\"\\ud800\"", "\"\\udc00\"", "\"\300\200\"", "\"\355\240\200\"",
    "\"\364\220\200\200\"", "\"\360\200\"", "{\"x\":0,\"\\u0078\":1}", "{} {}"};
  for (size_t i = 0; i < sizeof bad / sizeof *bad; i++)
    REQUIRE(reply(bad[i], "null", -32700));
  const char *invalid[] = {"[]", "null", "true", "{}", REQUEST "null,\"method\":\"ping\"}",
    REQUEST "2.5,\"method\":\"ping\"}",
    REQUEST "true,\"method\":\"ping\"}", "{\"jsonrpc\":\"1.0\",\"method\":\"ping\"}"};
  for (size_t i = 0; i < sizeof invalid / sizeof *invalid; i++)
    REQUIRE(reply(invalid[i], "null", -32600));
  REQUIRE(reply(REQUEST "0,\"method\":[]}", "0", -32600));
  REQUIRE(reply(REQUEST "\"req-1\"}", "\"req-1\"", -32600));
  REQUIRE(reply("{\"jsonrpc\":\"1.0\",\"id\":42,\"method\":\"ping\"}", "42", -32600));
  REQUIRE(reply(REQUEST "42,\"method\":\"ping\",\"result\":{}}", "42", -32600));
  REQUIRE(reply(REQUEST "4,\"method\":\"other\"}", "4", -32601));
  REQUIRE(reply(REQUEST "4,\"method\":\"other\",\"params\":[]}", "4", -32601));
  REQUIRE(reply(REQUEST "4,\"method\":\"ping\",\"params\":[]}", "4", -32602));
  REQUIRE(send_line("{\"jsonrpc\":\"2.0\",\"method\":\"tools/call\"}"));
  REQUIRE(send_line("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/cancelled\"}"));
  REQUIRE(reply(REQUEST "\"a\\\"b\",\"m\\u0065thod\":\"ping\"}", "\"a\\\"b\"", 0));
  REQUIRE(reply(REQUEST "-20000000000000001,\"method\":\"ping\"}", "-20000000000000001", 0));
  return 1;
}

static int limits(void) {
  static char bytes[8388609];
  const char *nested = REQUEST "7,\"method\":\"ping\",\"params\":{\"data\":";
  for (size_t extra = 0; extra <= 1; extra++) {
    size_t n = 62 + extra;
    memset(bytes, '[', n);
    memset(bytes + n, ']', n);
    REQUIRE(send_bytes(nested, strlen(nested)) && send_bytes(bytes, n*2) && send_line("}}"));
    REQUIRE(response(extra ? "null" : "7", extra ? -32700 : 0));
    n = 2042 + extra;
    for (size_t i = 0; i < n; i++) {
      bytes[2*i] = i ? ',' : '[';
      bytes[2*i+1] = '0';
    }
    REQUIRE(send_bytes(nested, strlen(nested)) && send_bytes(bytes, n*2) && send_line("]}}"));
    REQUIRE(response(extra ? "null" : "7", extra ? -32700 : 0));
    n = 8388608 + extra;
    memset(bytes, ' ', n);
    memcpy(bytes, PING, strlen(PING));
    REQUIRE(send_bytes(bytes, n) && send_line(""));
    REQUIRE(response(extra ? "null" : "7", extra ? -32600 : 0));
    n = 1048576 + extra;
    memset(bytes, 'x', n);
    bytes[0] = bytes[1] = '-';
    REQUIRE(send_bytes(CHECK, strlen(CHECK)) && send_bytes(bytes, n) && send_line(END));
    REQUIRE(response("2", 0));
    REQUIRE(json_test(answer, RESULT "json_type(?1,'$.result.isError')=?2", extra ? "true" : "false"));
    if (extra) REQUIRE(json_test(answer, RESULT "json_extract(" TEXT ",'$.diagnostic.code')='IO_SIZE'", NULL));
  }
  /* A full comment plus the printer's final LF fits exactly. Each
     escaped control byte takes six bytes in the single-line reply. */
  memcpy(bytes, "--", 2);
  size_t at = 2;
  for (size_t i = 2; i < 1048575; i++) {
    memcpy(bytes + at, "\\u0001", 6);
    at += 6;
  }
  REQUIRE(send_bytes(FMT, strlen(FMT)) && send_bytes(bytes, at) && send_line(END));
  REQUIRE(response("2", 0));
  REQUIRE(json_test(answer, RESULT "json_type(?1,'$.result.isError')='false' AND "
    "length(" TEXT ")=1048576 AND substr(" TEXT ",1,2)='--' AND substr(" TEXT ",-1)=char(10) AND "
    "length(replace(" TEXT ",char(1),''))=3", NULL));
  REQUIRE(reply(PING, "7", 0) && json_test(answer, PONG, NULL));
  return 1;
}

static int session(int trial) {
  char err[128], req[128], res[128];
  int a[2] = {-1, -1}, b[2] = {-1, -1};
  pid_t pid = -1;
  const char *args[] = {compiler, "mcp", NULL};
  int spawned = 0;
  int ok = 0;
  requests = replies = input = NULL;
  output = -1;
  snprintf(err, sizeof err, "%s/mcp%d.err", folder, trial);
  snprintf(req, sizeof req, "%s/mcp%d.in", folder, trial);
  snprintf(res, sizeof res, "%s/mcp%d.out", folder, trial);
  requests = fopen(req, "wb");
  replies = fopen(res, "wb");
  if (!requests || !replies || pipe(a) != 0 || pipe(b) != 0) goto fail;
  if (!start(&pid, args, err, NULL, a, b)) goto fail;
  spawned = 1;
  close(a[0]);
  a[0] = -1;
  close(b[1]);
  b[1] = -1;
  input = fdopen(a[1], "wb");
  if (!input) goto fail;
  a[1] = -1;
  output = b[0];
  b[0] = -1;
  if (trial == 0) ok = handshake() && operations() && malformed() && limits();
  else if (trial == 1) {
    const char *last = INIT "\"unknown\"" INFO;
    ok = send_bytes(last, strlen(last));
  } else {
    /* No reader remains when the server tries to flush the ping. */
    close(output);
    output = -1;
    ok = send_line(PING);
  }
  if (fclose(input)) ok = 0;
  input = NULL;
  if (trial == 1)
    ok = ok && response("1", 0) &&
         json_test(answer, RESULT "json_extract(?1,'$.result.protocolVersion')='2025-11-25'", NULL);
  if (output != -1) {
    if (ok) {
      struct pollfd wait = {output, POLLIN, 0};
      int ready;
      do { ready = poll(&wait, 1, 30000); } while (ready < 0 && errno == EINTR);
      if (ready != 1) ok = 0;
      else {
        char extra;
        ssize_t n;
        do { n = read(output, &extra, 1); } while (n < 0 && errno == EINTR);
        if (n != 0) ok = 0;
      }
    }
    close(output);
    output = -1;
  }
  if (fclose(requests)) ok = 0;
  requests = NULL;
  if (fclose(replies)) ok = 0;
  replies = NULL;
  if (!ok) {
    reap_failed(pid);
    REQUIRE(empty_file(err) && ok);
  }
  REQUIRE(exited(pid, trial == 2 ? 2 : 0));
  REQUIRE(empty_file(err));
  return 1;
fail:
  if (input) {
    fclose(input);
    input = NULL;
  }
  if (a[0] != -1) close(a[0]);
  if (a[1] != -1) close(a[1]);
  if (b[0] != -1) close(b[0]);
  if (b[1] != -1) close(b[1]);
  if (output != -1) {
    close(output);
    output = -1;
  }
  if (requests) {
    fclose(requests);
    requests = NULL;
  }
  if (replies) {
    fclose(replies);
    replies = NULL;
  }
  if (spawned) reap_failed(pid);
  fprintf(stderr, "%s line %d in %s failed session(%d) setup\n", __FILE__, __LINE__, folder, trial);
  return 0;
}

int wire_tests(void) {
  for (int n = 0; n < 3; n++) REQUIRE(session(n));
  printf("mcp: %u replies, notifications, malformed input, limits, EOF and output failure checked\n",
         responses);
  return 1;
}
