/* Local synthetic transport. No keys, network or user accounts. */
#ifndef USHER_GUARD_H
#define USHER_GUARD_H

#include <stddef.h>
#include <stdint.h>

#define GUARD_LIMIT 512u
#define GUARD_FIELD 768u
#define GUARD_HTTP 3072u
#define GUARD_TRAFFIC_CAP 1000000u
#define GUARD_SAMPLE_CENTS 5u

typedef struct {
  const char *p;
  size_t n;
} GuardBytes;

typedef struct {
  GuardBytes method, path, media, body, signature;
  unsigned signatures;
} GuardRequest;

typedef struct {
  unsigned status;
  char body[1024];
  char required[GUARD_FIELD];
  char receipt[GUARD_FIELD];
} GuardReply;

/* One terminal bucket per request, never a per-caller or per-verdict record. */
typedef struct {
  unsigned requests, payment_required, refused, unresolved, settled, mock_cents;
} GuardMeter;

typedef enum { MOCK_CONFIRM, MOCK_DECLINE, MOCK_UNKNOWN } MockResult;
typedef enum { NO_GRANT, APPROVED, CLOSED, FROZEN } GrantState;

typedef struct {
  unsigned cents;
  GuardMeter meter;
  GrantState state;
  MockResult settlement;
  unsigned serial, agreed_cents;
  uint64_t issued;
  char candidate[GUARD_LIMIT];
  size_t length;
} Guard;

int guard_init(Guard *g, unsigned cents);
/* Only the local fixture driver issues approvals. Each covers one exact
   byte sequence. Times are synthetic seconds on the same clock. */
int mock_issue(Guard *g, GuardBytes body, unsigned agreed_cents, uint64_t now,
               MockResult result, char *token, size_t cap);
int guard_handle(Guard *g, const GuardRequest *q, uint64_t now, GuardReply *r);
int guard_http(const GuardReply *r, char *dst, size_t cap);
int guard_totals(const GuardMeter *meter, char *dst, size_t cap);

#endif
