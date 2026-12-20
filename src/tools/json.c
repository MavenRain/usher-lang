#include "tools/json.h"
#include "tools/tools.h"
#include <string.h>

typedef struct {
  Document *doc;
  const char *s, *end;
  size_t used;
  Output text;
} Reader;

static int equal(Slice x, Slice y) {
  return x.len == y.len && !memcmp(x.data, y.data, x.len);
}

static Slice literal(const char *s) {
  return (Slice){s, strlen(s)};
}

int is_string(const ValueNode *v, const char *s) {
  return v && v->kind == STRING && equal(v->string, literal(s));
}

static int take(Reader *r, char c) {
  if (r->s == r->end || *r->s != c) return 0;
  r->s++;
  return 1;
}

static void spaces(Reader *r) {
  while (take(r, ' ') || take(r, '\t') || take(r, '\r') || take(r, '\n')) {}
}

static int word(Reader *r, const char *s) {
  size_t n = strlen(s);
  if ((size_t)(r->end - r->s) < n || memcmp(r->s, s, n)) return 0;
  r->s += n;
  return 1;
}

static int hex4(Reader *r, unsigned *value) {
  if (r->end - r->s < 4) return 0;
  unsigned x = 0;
  for (unsigned i = 0; i < 4; i++) {
    unsigned char c = (unsigned char)*r->s++;
    x *= 16;
    if (c >= '0' && c <= '9') x += c - '0';
    else if (c >= 'A' && c <= 'F') x += c - 'A' + 10;
    else if (c >= 'a' && c <= 'f') x += c - 'a' + 10;
    else return 0;
  }
  *value = x;
  return 1;
}

static int unicode_escape(Reader *r) {
  unsigned x, y;
  if (!hex4(r, &x)) return 0;
  if (x >= 0xd800 && x <= 0xdbff) {
    if (!word(r, "\\u") || !hex4(r, &y) || y < 0xdc00 || y > 0xdfff) return 0;
    x = 0x10000 + ((x - 0xd800) << 10) + y - 0xdc00;
  } else if (x >= 0xdc00 && x <= 0xdfff) return 0;
  unsigned n = x < 0x80 ? 1 : x < 0x800 ? 2 : x < 0x10000 ? 3 : 4;
  static const unsigned lead[] = {0, 0, 0xc0, 0xe0, 0xf0};
  char bytes[4];
  for (unsigned i = n; i > 1; i--) {
    bytes[i-1] = (char)(0x80 | (x & 63));
    x >>= 6;
  }
  bytes[0] = (char)(lead[n] | x);
  emit_bytes(&r->text, bytes, n);
  return !r->text.failed;
}

static int escape(Reader *r) {
  static const char spelling[] = "\"\\/bfnrt";
  static const char decoded[] = "\"\\/\b\f\n\r\t";
  if (take(r, 'u')) return unicode_escape(r);
  for (size_t i = 0; i < sizeof spelling - 1; i++) {
    if (!take(r, spelling[i])) continue;
    emit_bytes(&r->text, decoded + i, 1);
    return !r->text.failed;
  }
  return 0;
}

static int string(Reader *r, Slice *dest) {
  if (!take(r, '"')) return 0;
  size_t start = r->text.len;
  while (!take(r, '"')) {
    if (r->s == r->end || (unsigned char)*r->s < 32) return 0;
    if (take(r, '\\')) {
      if (!escape(r)) return 0;
    } else {
      size_t n = utf8_width(r->s, (size_t)(r->end - r->s));
      if (!n) return 0;
      emit_bytes(&r->text, r->s, n);
      r->s += n;
    }
  }
  *dest = (Slice){r->text.data + start, r->text.len - start};
  return !r->text.failed;
}

static int digits(Reader *r) {
  const char *start = r->s;
  while (r->s < r->end && *r->s >= '0' && *r->s <= '9') r->s++;
  return start != r->s;
}

/* Check number syntax without rounding a numeric request ID. */
static int number(Reader *r, ValueNode *v) {
  take(r, '-');
  if (!take(r, '0') && !digits(r)) return 0;
  v->kind = INTEGER;
  if (take(r, '.')) {
    if (!digits(r)) return 0;
    v->kind = OTHER;
  }
  if (take(r, 'e') || take(r, 'E')) {
    if (!take(r, '+')) take(r, '-');
    if (!digits(r)) return 0;
    v->kind = OTHER;
  }
  return 1;
}

static const ValueNode *lookup(const ValueNode *object, const ValueNode *end, Slice key) {
  for (const ValueNode *f = object + 1; f < end; f = f->end)
    if (equal(f->key, key)) return f;
  return NULL;
}

const ValueNode *member(const ValueNode *object, const char *key) {
  if (!object || object->kind != OBJECT) return NULL;
  return lookup(object, object->end, literal(key));
}

static int value(Reader *r, unsigned depth, Slice key);

static int container(Reader *r, unsigned depth, ValueNode *v) {
  if (depth >= JSON_DEPTH) return 0;
  v->kind = *r->s++ == '{' ? OBJECT : ARRAY;
  char stop = v->kind == OBJECT ? '}' : ']';
  spaces(r);
  if (take(r, stop)) return 1;
  do {
    Slice key = {0};
    if (v->kind == OBJECT) {
      spaces(r);
      if (!string(r, &key) || lookup(v, r->doc->nodes + r->used, key)) return 0;
      spaces(r);
      if (!take(r, ':')) return 0;
    }
    if (!value(r, depth + 1, key)) return 0;
    spaces(r);
  } while (take(r, ','));
  return take(r, stop);
}

static int value(Reader *r, unsigned depth, Slice key) {
  spaces(r);
  if (r->s == r->end || r->used >= JSON_VALUES) return 0;
  ValueNode *v = &r->doc->nodes[r->used++];
  v->key = key;
  v->raw.data = r->s;
  if (*r->s == '{' || *r->s == '[') {
    if (!container(r, depth, v)) return 0;
  } else if (*r->s == '"') {
    v->kind = STRING;
    if (!string(r, &v->string)) return 0;
  } else if (word(r, "null") || word(r, "true") || word(r, "false")) {
    v->kind = OTHER;
  } else if (!number(r, v)) return 0;
  v->raw.len = (size_t)(r->s - v->raw.data);
  v->end = r->doc->nodes + r->used;
  return 1;
}

const ValueNode *read_json(Document *doc, const char *line, size_t len) {
  if (len > LINE_BYTES) return NULL;
  Reader r = {doc, line, line + len, 0, {doc->decoded, sizeof doc->decoded, 0, 0}};
  if (!value(&r, 0, (Slice){0})) return NULL;
  spaces(&r);
  return r.s == r.end ? doc->nodes : NULL;
}
