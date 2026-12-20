/* Synchronous MCP over local stdio. A request can supply source bytes.
   It cannot select a path, store, executable command or delivery action. */
#include "tools/json.h"
#include "tools/tools.h"

#include <stdlib.h>
#include <string.h>

#define CURRENT "2025-11-25"
#define EARLIER "2025-06-18"

typedef enum { NEW_CLIENT, INITIALIZING, READY } Phase;

/* One raw ID, escaped source or a small checker report, and the envelope. */
#define REPLY_BYTES (LINE_BYTES + 6 * SOURCE_MAX_BYTES + REPORT_BYTES + 4096)
typedef struct {
  char line[LINE_BYTES];
  Document doc;
  char reply[REPLY_BYTES];
} Session;

static void begin(Output *out, const ValueNode *id) {
  emit_text(out, "{\"jsonrpc\":\"2.0\",\"id\":");
  if (id) emit_bytes(out, id->raw.data, id->raw.len);
  else emit_text(out, "null");
}

static void error(Output *out, const ValueNode *id, int code, const char *message) {
  char s[64];
  int n = snprintf(s, sizeof s, ",\"error\":{\"code\":%d,\"message\":", code);
  if (n <= 0 || (size_t)n >= sizeof s) {
    out->failed = 1;
    return;
  }
  begin(out, id);
  emit_bytes(out, s, (size_t)n);
  emit_json(out, message, strlen(message));
  emit_text(out, "}}");
}

static void result(Output *out, const ValueNode *id, const char *json) {
  begin(out, id);
  emit_text(out, ",\"result\":");
  emit_text(out, json);
  emit_text(out, "}");
}

static int has_kind(const ValueNode *v, Kind kind) {
  return v && v->kind == kind;
}

static void initialize(Output *out, Phase *phase, const ValueNode *id, const ValueNode *params) {
  if (*phase != NEW_CLIENT) {
    error(out, id, -32600, "Already initialized");
    return;
  }
  if (params && params->kind != OBJECT) {
    error(out, id, -32602, "Expected an object for params");
    return;
  }
  const ValueNode *version = member(params, "protocolVersion");
  const ValueNode *client = member(params, "clientInfo");
  if (!has_kind(version, STRING) || !has_kind(member(params, "capabilities"), OBJECT) ||
      !has_kind(member(client, "name"), STRING) || !has_kind(member(client, "version"), STRING)) {
    error(out, id, -32602, "Expected protocolVersion, capabilities and clientInfo with name and version");
    return;
  }
  *phase = INITIALIZING;
  begin(out, id);
  emit_text(out, ",\"result\":{\"protocolVersion\":\"");
  emit_text(out, is_string(version, EARLIER) ? EARLIER : CURRENT);
  emit_text(out, "\",\"capabilities\":{\"tools\":{}},"
                 "\"serverInfo\":{\"name\":\"usher-lang\",\"version\":\"S13\"}}}");
}

#define INPUT_SCHEMA "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"source\":" \
  "{\"type\":\"string\",\"description\":\"Complete Usher source, up to 1048576 UTF-8 bytes\"}}," \
  "\"required\":[\"source\"],\"additionalProperties\":false}"
static const char tools[] =
  "{\"tools\":[{\"name\":\"check\",\"description\":\"Check declarations, proofs and entry safety. "
  "Return JSON with counts, a diagnostic and a fix hint.\"," INPUT_SCHEMA "},"
  "{\"name\":\"fmt\",\"description\":\"Parse and format Usher source. "
  "Use check separately for types and proofs.\"," INPUT_SCHEMA "}]}";

static int source_tool(int format, Slice source, Output *out, const ValueNode *id) {
  Diag diag;
  Arena arena;
  Progress counts = {0};
  char report[REPORT_BYTES];
  Output text = {report, sizeof report, 0, 0};
  int status = 2;
  diag_init(&diag);
  arena_init(&arena, ARENA_LIMIT_BYTES);
  if (source.len > SOURCE_MAX_BYTES) {
    diag_fail(&diag, "IO_SIZE", NULL, "input is larger than %zu bytes", SOURCE_MAX_BYTES);
  } else {
    /* Match the allocation in read_source, including for small requests.
       The reserve at the end of a check must not depend on the transport. */
    char *src = arena_alloc(&arena, SOURCE_MAX_BYTES + 1);
    if (!src) diag_fail(&diag, "OOM", NULL, "no memory for input");
    else {
      memcpy(src, source.data, source.len);
      if (!format) status = check_text(&arena, "input", src, source.len, &counts, &diag);
      else {
        text.data = arena_alloc(&arena, SOURCE_MAX_BYTES);
        text.cap = SOURCE_MAX_BYTES;
        if (!text.data) diag_fail(&diag, "OOM", NULL, "no room for output");
        else status = format_source(&arena, "input", src, source.len, &text, &diag);
      }
    }
  }
  if (!format) check_report(&text, status, &counts, &diag);
  else if (status) {
    int n = diag.set ? snprintf(report, sizeof report, "langc: %s: %s: %s\n",
                                diag.code, diag.def, diag.msg) : -1;
    text = (Output){report, sizeof report, n < 0 ? 0 : (size_t)n, n < 0 || (size_t)n >= sizeof report};
  }
  if (!text.failed) {
    begin(out, id);
    emit_text(out, ",\"result\":{\"content\":[{\"type\":\"text\",\"text\":");
    emit_json(out, text.data, text.len);
    emit_text(out, status ? "}],\"isError\":true}}" : "}],\"isError\":false}}");
  }
  arena_release(&arena);
  return !text.failed;
}

static void call(Output *out, const ValueNode *id, const ValueNode *params) {
  const ValueNode *name = member(params, "name");
  const ValueNode *args = member(params, "arguments");
  const ValueNode *src = member(args, "source");
  int format = is_string(name, "fmt");
  if (!format && !is_string(name, "check")) {
    error(out, id, -32602, "Expected tool check or fmt");
    return;
  }
  if (!has_kind(src, STRING) || src != args + 1 || src->end != args->end) {
    error(out, id, -32602, "Expected just the string argument source");
    return;
  }
  if (!source_tool(format, src->string, out, id))
    error(out, id, -32603, "Cannot encode the tool result");
}

static void dispatch(Output *out, Phase *phase, const ValueNode *msg) {
  if (!msg) {
    error(out, NULL, -32700, "Parse error");
    return;
  }
  const ValueNode *id = member(msg, "id");
  const ValueNode *method = member(msg, "method");
  const ValueNode *params = member(msg, "params");
  int valid_id = has_kind(id, STRING) || has_kind(id, INTEGER);
  if (!is_string(member(msg, "jsonrpc"), "2.0") || !has_kind(method, STRING) ||
      member(msg, "result") || member(msg, "error") || (id && !valid_id)) {
    error(out, valid_id ? id : NULL, -32600, "Invalid Request");
    return;
  }
  if (!id) {
    if (*phase == INITIALIZING && is_string(method, "notifications/initialized") &&
        (!params || params->kind == OBJECT)) *phase = READY;
    return;
  }
  if (is_string(method, "initialize")) initialize(out, phase, id, params);
  else if (is_string(method, "ping")) {
    if (params && params->kind != OBJECT) error(out, id, -32602, "Expected an object for params");
    else result(out, id, "{}");
  } else if (!is_string(method, "tools/list") && !is_string(method, "tools/call"))
    error(out, id, -32601, "Method not found");
  else if (*phase != READY)
    error(out, id, -32002, "Send initialize and notifications/initialized first");
  else if (params && params->kind != OBJECT)
    error(out, id, -32602, "Expected an object for params");
  else if (is_string(method, "tools/list")) {
    if (member(params, "cursor")) error(out, id, -32602, "No pagination cursor is available");
    else result(out, id, tools);
  } else call(out, id, params);
}

static int exchange(Session *session) {
  Phase phase = NEW_CLIENT;
  for (;;) {
    size_t n = 0;
    int c, long_line = 0;
    while ((c = fgetc(stdin)) != EOF && c != '\n') {
      if (n < LINE_BYTES) session->line[n++] = (char)c;
      else long_line = 1;
    }
    if (ferror(stdin)) return 2;
    if (c == EOF && n == 0) return 0;
    Output out = {session->reply, sizeof session->reply, 0, 0};
    if (long_line) error(&out, NULL, -32600, "Request exceeds 8388608 bytes");
    else dispatch(&out, &phase, read_json(&session->doc, session->line, n));
    if (out.failed) return 2;
    if (out.len) {
      emit_text(&out, "\n");
      if (!flush_output(&out)) return 2;
    }
    if (c == EOF) return 0;
  }
}

int mcp_command(void) {
  Session *session = malloc(sizeof *session);
  if (!session) return 2;
  int status = exchange(session);
  free(session);
  return status;
}
