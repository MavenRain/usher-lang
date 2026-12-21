/* The local transport accepts just the canonical synthetic profile.
   No field is a credential or an instruction to contact a host. */
#include "guard/wire.h"

#include <stdio.h>
#include <string.h>

static const char resource[] =
  "{\"url\":\"https://example.invalid/v1/check-guard\","
  "\"description\":\"Local mock. One addsPin verdict, pass or refusal.\","
  "\"mimeType\":\"application/json\"}";

static int fits(int n, size_t cap) {
  return n >= 0 && (size_t)n < cap;
}

static int terms(unsigned cents, char *dst, size_t cap) {
  return cents >= 1 && cents <= 20 && fits(snprintf(dst, cap,
      "{\"scheme\":\"exact\",\"network\":\"fixture:local\",\"amount\":\"%u\","
      "\"asset\":\"mock-usd-cent\",\"payTo\":\"fixture-only\",\"maxTimeoutSeconds\":%u,"
      "\"extra\":{\"price\":\"USD 0.%02u\",\"simulated\":true}}",
      cents, MOCK_SECONDS, cents), cap);
}

/* Only bounded, locally generated ASCII goes into a payment field. */
static int encode(const char *json, char *dst, size_t cap) {
  static const char digits[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const unsigned char *p = (const unsigned char *)json;
  size_t n = strlen(json), pos = 0;
  if (!cap || (n + 2) / 3 > (cap - 1) / 4) return 0;
  for (size_t i = 0; i < n; i += 3) {
    unsigned v = (unsigned)p[i] << 16;
    if (i + 1 < n) v |= (unsigned)p[i + 1] << 8;
    if (i + 2 < n) v |= p[i + 2];
    dst[pos++] = digits[v >> 18];
    dst[pos++] = digits[(v >> 12) & 63];
    dst[pos++] = i + 1 < n ? digits[(v >> 6) & 63] : '=';
    dst[pos++] = i + 2 < n ? digits[v & 63] : '=';
  }
  dst[pos] = 0;
  return 1;
}

int offer(unsigned cents, int declined, GuardReply *r) {
  char quote[256];
  *r = (GuardReply){0};
  r->status = 402;
  return terms(cents, quote, sizeof quote) &&
         fits(snprintf(r->body, sizeof r->body,
             "{\"x402Version\":2,\"error\":\"Payment required\","
             "\"resource\":%s,\"accepts\":[%s]}", resource, quote), sizeof r->body) &&
         encode(r->body, r->required, sizeof r->required) &&
         (!declined || encode("{\"success\":false,\"errorReason\":\"fixture_declined\","
                              "\"transaction\":\"\",\"network\":\"fixture:local\"}",
                              r->receipt, sizeof r->receipt));
}

int mock_field(unsigned cents, unsigned serial, char *dst, size_t cap) {
  char quote[256], json[512];
  return terms(cents, quote, sizeof quote) &&
         fits(snprintf(json, sizeof json,
             "{\"x402Version\":2,\"resource\":%s,\"accepted\":%s,"
             "\"payload\":{\"fixture\":\"%u\"}}", resource, quote, serial), sizeof json) &&
         encode(json, dst, cap);
}

int mock_receipt(unsigned serial, GuardReply *r) {
  char json[128];
  return fits(snprintf(json, sizeof json,
              "{\"success\":true,\"transaction\":\"mock-%u\",\"network\":\"fixture:local\"}",
              serial), sizeof json) && encode(json, r->receipt, sizeof r->receipt);
}

static const char *reason(unsigned status) {
  switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 402: return "Payment Required";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 413: return "Content Too Large";
    case 415: return "Unsupported Media Type";
    case 422: return "Unprocessable Content";
    case 500: return "Internal Server Error";
    case 503: return "Service Unavailable";
    default: return NULL;
  }
}

int guard_http(const GuardReply *r, char *dst, size_t cap) {
  if (!r || !dst || !cap || !reason(r->status) ||
      !memchr(r->body, 0, sizeof r->body) || !memchr(r->required, 0, sizeof r->required) ||
      !memchr(r->receipt, 0, sizeof r->receipt) || strpbrk(r->required, "\r\n") ||
      strpbrk(r->receipt, "\r\n")) return 0;
  int n = snprintf(dst, cap,
      "HTTP/1.1 %u %s\r\nContent-Type: application/json\r\nCache-Control: no-store\r\n"
      "Content-Length: %zu\r\n%s%s%s%s%s%s%s\r\n%s", r->status, reason(r->status),
      strlen(r->body), r->status == 405 ? "Allow: POST\r\n" : "",
      r->required[0] ? "PAYMENT-REQUIRED: " : "", r->required, r->required[0] ? "\r\n" : "",
      r->receipt[0] ? "PAYMENT-RESPONSE: " : "", r->receipt, r->receipt[0] ? "\r\n" : "",
      r->body);
  if (!fits(n, cap)) dst[0] = 0;
  return fits(n, cap);
}

int guard_totals(const GuardMeter *m, char *dst, size_t cap) {
  if (!m || !dst || !cap) return 0;
  int n = snprintf(dst, cap,
      "{\"scope\":\"synthetic\",\"requests\":%u,\"paymentRequired\":%u,\"refused\":%u,"
      "\"unresolved\":%u,\"settled\":%u,\"mockCents\":%u}",
      m->requests, m->payment_required, m->refused, m->unresolved, m->settled, m->mock_cents);
  if (!fits(n, cap)) dst[0] = 0;
  return fits(n, cap);
}
