#include "tools/tools.h"
#include <string.h>

void emit_bytes(Output *out, const char *s, size_t n) {
  if (out->failed || !n) return;
  if (n > out->cap - out->len) {
    out->failed = 1;
    return;
  }
  memcpy(out->data + out->len, s, n);
  out->len += n;
}

void emit_text(Output *out, const char *s) {
  emit_bytes(out, s, strlen(s));
}

int flush_output(const Output *out) {
  return !out->failed && fwrite(out->data, 1, out->len, stdout) == out->len &&
         fflush(stdout) == 0 && !ferror(stdout);
}

/* Accept just shortest UTF-8 encodings of Unicode scalar values. */
size_t utf8_width(const char *s, size_t n) {
  const unsigned char *p = (const unsigned char *)s;
  if (!n) return 0;
  if (p[0] < 0x80) return 1;
  if (p[0] < 0xc2 || p[0] > 0xf4) return 0;
  size_t width = p[0] < 0xe0 ? 2 : p[0] < 0xf0 ? 3 : 4;
  if (n < width) return 0;
  for (size_t i = 1; i < width; i++)
    if ((p[i] & 0xc0) != 0x80) return 0;
  if ((p[0] == 0xe0 && p[1] < 0xa0) || (p[0] == 0xed && p[1] >= 0xa0) ||
      (p[0] == 0xf0 && p[1] < 0x90) || (p[0] == 0xf4 && p[1] >= 0x90)) return 0;
  return width;
}

void emit_json(Output *out, const char *s, size_t n) {
  static const char hex[] = "0123456789abcdef";
  emit_text(out, "\"");
  for (size_t i = 0; i < n && !out->failed;) {
    unsigned char c = (unsigned char)s[i];
    size_t width = utf8_width(s + i, n - i);
    if (!width || c < 32) {
      /* Paths can contain arbitrary bytes. A diagnostic can end mid-scalar. */
      char escape[] = {'\\', 'u', '0', '0', hex[c >> 4], hex[c & 15]};
      emit_bytes(out, escape, sizeof escape);
      i++;
    } else {
      if (c == '"' || c == '\\') emit_text(out, "\\");
      emit_bytes(out, s + i, width);
      i += width;
    }
  }
  emit_text(out, "\"");
}
