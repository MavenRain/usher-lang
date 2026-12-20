/* Independent complete recordings and one-change neighbors. */
#include "fixtures.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *const names[EXAMPLES] = {
  "addition", "invalid flag", "receipt", "lost before", "lost after",
  "failed current", "failed events", "reentrant", "repeat", "malformed",
  "policy stop", "bad literal", "no primitive", "shared", "detached"
};

static void put(unsigned char *t, unsigned index, uint64_t x) {
  for (unsigned j = 0; j < 8; j++) {
    t[24 + 8 * index + j] = (unsigned char)(x & 255);
    x >>= 8;
  }
}

void example_run(enum Example id, ExampleRun *run) {
  unsigned char *t = run->data;
  const uint64_t initial = UINT64_C(432347763334906369);
  const uint64_t acknowledged = UINT64_C(2738190772548600321);
  const uint64_t tag = UINT64_C(1) << 63;
  uint64_t current = initial, events = acknowledged;
  unsigned char event = 8, answer = 8, inserted = 1, gate = 1;
  memset(t, 0, 224);
  run->name = names[id];
  run->draft = id >= RECEIPT;
  run->file = run->draft ? "provider/draft.lang" : "examples/entries.lang";
  run->entry = run->draft ? "reviewThis" : id == ADDITION ? "addPrice" : "pick";
  t[0] = t[3] = 1;
  if (id == ADDITION) {
    t[22] = 2;
    put(t, 0, 19);
    put(t, 1, 23);
    put(t, 24, 42);
    return;
  }
  if (id == INVALID_FLAG) {
    t[2] = t[23] = 1;
    t[22] = 3;
    put(t, 0, 2);
    put(t, 1, 8);
    put(t, 2, 9);
    return;
  }

  t[1] = 1;
  t[2] = id == RECEIPT || id == MALFORMED ? 2 : id == LOST_BEFORE ? 1 : 0;
  if (t[2] == 2) {
    put(t, 0, 1);
    put(t, 1, 2);
    put(t, 2, 3);
    t[11] = 1;
  } else {
    put(t, 0, id == POLICY_STOP ? 262657 : 197121);
  }
  put(t, 3, 5);
  put(t, 5, 128);
  put(t, 6, 29);
  memcpy(t + 80, "Keep it as a regression test.", 29);
  if (id == NESTED || id == REPEATED) {
    t[4] = 1;
    t[5] = id == REPEATED;
    t[13] = id == REPEATED ? 3 : 2;
    put(t, 24, 6);
    return;
  }
  t[6] = t[18] = 1;
  if (id == BAD_TEXT) {
    t[80] = 13;
    put(t, 24, 6);
    return;
  }
  t[19] = 1;
  if (id == POLICY_STOP) {
    put(t, 24, 2);
    return;
  }
  t[7] = 1;
  t[9] = t[2] == 2 ? 2 : 1;
  if (id == EARLY_ERROR) {
    put(t, 11, tag + 7);
    put(t, 14, tag + 7);
    put(t, 24, 7);
    return;
  }
  put(t, 11, current);
  put(t, 13, initial);
  put(t, 14, current);
  put(t, 16, 16);
  put(t, 17, 32);
  t[8] = 2;
  t[10] = t[9];
  t[15] = 1;
  switch (id) {
    case LOST_BEFORE:
      events = initial + (UINT64_C(2) << 61);
      inserted = 0;
      event = answer = 9;
      break;
    case LOST_AFTER:
      events = initial + (UINT64_C(3) << 61);
      event = 10;
      answer = 9;
      break;
    case LATE_ERROR:
      events = tag + 7;
      gate = inserted = 0;
      event = answer = 7;
      break;
    case MALFORMED:
      t[10] = 4;
      events = tag;
      gate = inserted = 0;
      event = answer = 6;
      break;
    case NO_PRIMITIVE:
      events = initial;
      event = answer = 3;
      inserted = 0;
      break;
    case SHARED_BOOK:
      events = acknowledged + (UINT64_C(1) << 59);
      event = answer = 6;
      inserted = gate = 0;
      break;
    case DETACHED:
      events = acknowledged + (UINT64_C(1) << 60);
      event = answer = 6;
      inserted = 0;
      break;
    case RECEIPT:
      break;
    case ADDITION: case INVALID_FLAG: case EARLY_ERROR: case NESTED:
    case REPEATED: case POLICY_STOP: case BAD_TEXT: case EXAMPLES:
      return;
  }
  t[14] = gate;
  t[16] = inserted;
  t[17] = event;
  put(t, 12, id == MALFORMED ? tag + 1 : events);
  put(t, 15, events);
  if (inserted) {
    put(t, 18, 197121);
    put(t, 19, 29);
    memcpy(t + 184, "Keep it as a regression test.", 29);
  }
  put(t, 24, answer);
}

typedef struct {
  enum Example id;
  unsigned pos, mask;
  const char *what;
} Fault;

static const Fault faults[] = {
  {ADDITION, 0, 1, "trace version"},
  {ADDITION, 1, 1, "entry class"},
  {ADDITION, 2, 2, "scalar component"},
  {ADDITION, 3, 1, "missing completion"},
  {ADDITION, 22, 1, "arity"},
  {ADDITION, 24, 1, "operand"},
  {ADDITION, 152, 1, "unused word"},
  {ADDITION, 216, 1, "sum"},
  {INVALID_FLAG, 23, 1, "flag validation"},
  {INVALID_FLAG, 24, 2, "changed flag"},
  {INVALID_FLAG, 216, 9, "invalid returned the else value"},
  {RECEIPT, 4, 1, "entry guard"},
  {RECEIPT, 5, 1, "stale initial book"},
  {RECEIPT, 6, 1, "hidden journal"},
  {RECEIPT, 7, 3, "events first"},
  {RECEIPT, 8, 3, "current twice"},
  {RECEIPT, 9, 2, "pending first read"},
  {RECEIPT, 10, 2, "pending last read"},
  {RECEIPT, 11, 1, "absent pin with value"},
  {RECEIPT, 12, 1, "explicit zero pin"},
  {RECEIPT, 14, 1, "closed gate"},
  {RECEIPT, 15, 1, "free attempt"},
  {RECEIPT, 16, 1, "omitted insert"},
  {RECEIPT, 18, 1, "range"},
  {RECEIPT, 19, 1, "printable"},
  {RECEIPT, 20, 1, "extra model call"},
  {RECEIPT, 21, 1, "extra model byte"},
  {RECEIPT, 25, 1, "wide provider"},
  {RECEIPT, 32, 1, "endpoint"},
  {RECEIPT, 40, 1, "incarnation"},
  {RECEIPT, 56, 1, "omitted prompt with value"},
  {RECEIPT, 66, 1, "outside page"},
  {RECEIPT, 72, 3, "size refused by policy"},
  {RECEIPT, 80, 1, "changed frozen input"},
  {RECEIPT, 119, 128, "high bit in typed observation"},
  {RECEIPT, 120, 1, "swapped recipient"},
  {RECEIPT, 128, 1, "different events argument"},
  {RECEIPT, 136, 1, "different first answer"},
  {RECEIPT, 149, 1, "different last epoch"},
  {RECEIPT, 152, 1, "use number"},
  {RECEIPT, 160, 1, "request number"},
  {RECEIPT, 168, 1, "wrong insertion target"},
  {RECEIPT, 176, 1, "wrong insertion length"},
  {RECEIPT, 184, 1, "payload"},
  {RECEIPT, 215, 1, "padded write"},
  {RECEIPT, 223, 1, "status high bit"},
  {LOST_BEFORE, 16, 1, "invented lost write"},
  {LOST_AFTER, 16, 1, "erased lost write"},
  {LOST_AFTER, 17, 3, "other lost branch"},
  {LOST_AFTER, 216, 1, "inferred receipt"},
  {EARLY_ERROR, 15, 1, "paid current"},
  {LATE_ERROR, 15, 1, "free events"},
  {NESTED, 5, 1, "spent before return"},
  {REPEATED, 6, 1, "second journal"},
  {MALFORMED, 10, 7, "forged failure"},
  {POLICY_STOP, 7, 1, "read after policy stop"},
  {BAD_TEXT, 19, 1, "accepted CR"},
  {NO_PRIMITIVE, 216, 5, "unsupported changed"},
  {SHARED_BOOK, 14, 1, "ignored shared book"},
  {DETACHED, 16, 1, "detached write"}
};

int test_records(CheckRun check) {
  unsigned count = 0;
  int failed = 0;
  ExampleRun run;
  unsigned char data[224];
  for (int i = 0; i < EXAMPLES; i++) {
    example_run((enum Example)i, &run);
    if (check(&run, run.data) != 1) {
      fprintf(stderr, "%s: expected valid recording\n", run.name);
      failed++;
    }
  }
  for (size_t i = 0; i < sizeof faults / sizeof faults[0]; i++) {
    const Fault *f = faults + i;
    example_run(f->id, &run);
    memcpy(data, run.data, 224);
    data[f->pos] ^= (unsigned char)f->mask;
    if (check(&run, data) != 0) {
      fprintf(stderr, "%s: expected refusal of %s at %u\n", run.name, f->what, f->pos);
      failed++;
    }
    count++;
  }
  printf("records: %d complete, %u changes, %d mismatches\n",
         EXAMPLES, count, failed);
  return failed == 0;
}
