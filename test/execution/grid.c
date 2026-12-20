/* Consume the S10/S11 evaluator controls and complete answers that
   the preceding gates compared to the actual three targets. */
#include "proof/circuit.h"
#include "proof/proof.h"
#include "proof/sponge.h"
#include "../component/edges.h"

#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#define ROOT "build/check/"
#define NATIVE ROOT "native/"
#define COMPONENT ROOT "component/"

typedef struct {
  const char *name, *source;
  unsigned count;
} Batch;

static const Batch scalars[] = {
  {"examples-algebra", "examples/algebra.lang", 13},
  {"examples-entries", "examples/entries.lang", 772},
  {"examples-equality", "examples/equality.lang", 2},
  {"examples-formers", "examples/formers.lang", 27},
  {"examples-functions", "examples/functions.lang", 26},
  {"examples-inventory", "examples/inventory.lang", 8},
  {"examples-laws", "examples/laws.lang", 0},
  {"examples-monad", "examples/monad.lang", 0},
  {"examples-sigma", "examples/sigma.lang", 2},
  {"examples-universes", "examples/universes.lang", 0},
  {"safety-bounded-index", "test/safety/bounded-index.lang", 115},
  {"safety-checked-index", "test/safety/checked-index.lang", 311},
  {"safety-fin", "test/safety/fin.lang", 2},
  {"safety-handled", "test/safety/handled.lang", 423},
  {"safety-nested", "test/safety/nested.lang", 1025},
  {"safety-safe", "test/safety/safe.lang", 353},
  {"native-words", NATIVE "words.lang", 12},
  {"deep", NATIVE "deep.lang", 3}
};

static const Batch drafts[] = {
  {"reviewThis", "provider/draft.lang", 4},
  {"wordPolicy", ROOT "run-word.lang", 1188},
  {"anyDraft", "provider/draft.lang", 823},
  {"edges", "provider/draft.lang", 24}
};
static const unsigned draft_proofs[sizeof drafts / sizeof drafts[0]] = {6, 9, 54, 12};

static int number(const char *s, uint64_t *n) {
  if (!s || *s < '0' || *s > '9') return 0;
  char *end;
  errno = 0;
  uintmax_t value = strtoumax(s, &end, 10);
  if (errno || *end || value > UINT64_MAX) return 0;
  *n = (uint64_t)value;
  return 1;
}

static int unhex(const char *s, unsigned char *out, unsigned count) {
  static const char digits[] = "0123456789abcdef";
  if (!s || strlen(s) != 2*count) return 0;
  for (unsigned i = 0; i < count; i++) {
    const char *hi = strchr(digits, s[2*i]), *lo = strchr(digits, s[2*i+1]);
    if (!hi || !lo) return 0;
    out[i] = (unsigned char)((hi-digits)*16 + (lo-digits));
  }
  return 1;
}

/* One sample per entry and target. For drafts distinguish read site,
   result and actual insertion. Check every row at the constraint level. */
typedef struct {
  unsigned char scalar[1024][2], draft[3][4][10];
  unsigned proofs;
} Coverage;

static int matches(const Program *p, const unsigned char *record,
                   Coverage *cover, size_t entry) {
  Circuit c = {0};
  Recording r;
  int ok = machine_constraints(&c, p, &r, record) && circuit_satisfied(&c);
  circuit_free(&c);
  if (!ok || !cover) return ok;
  unsigned char *seen;
  if (p->draft) {
    unsigned site = !record[7] ? 0u : !record[8] ? 1u : record[16] ? 3u : 2u;
    if (record[216] > 9) return 0;
    seen = &cover->draft[record[2]][site][record[216]];
  } else {
    seen = &cover->scalar[entry][record[2]];
  }
  if (*seen) return 1;
  Proof proof;
  unsigned char pub[176], keys[80];
  ok = prove_execution(p, record, keys, pub, &proof) && verify_execution(p, pub, &proof) &&
       open_record(p, pub, 0, record, keys) && open_record(p, pub, 1, record+216, keys+40);
  free_proof(&proof);
  if (ok) {
    *seen = 1;
    cover->proofs++;
  }
  return ok;
}

static void field(unsigned char *t, unsigned i, uint64_t n) {
  put_le(t + 24 + 8*i, n, 8);
}

static int scalar(const CheckedUnit *u, char *call, char *answer, Coverage *cover) {
  const char *entry = strtok(call, " \n");
  unsigned char t[224] = {0};
  Program p;
  Diag d;
  uint64_t x;
  diag_init(&d);
  if (!entry || !select_program(u, entry, &p, &d)) return 0;
  t[0] = t[3] = 1;
  t[22] = (unsigned char)p.entry->param_count;
  for (unsigned i = 0; i < t[22]; i++) {
    if (!number(strtok(NULL, " \n"), &x)) return 0;
    if (p.entry->params[i] == IR_SCALAR_FLAG && x > 1) t[23] = 1;
    field(t, i, x);
  }
  if (strtok(NULL, " \n") || !number(strtok(answer, " \n"), &x) || strtok(NULL, " \n"))
    return 0;
  field(t, 24, x);
  size_t index = (size_t)(p.entry - u->user.funcs);
  if (!matches(&p, t, cover, index)) return 0;
  t[2] = 1;
  return matches(&p, t, cover, index);
}

/* Convert the independent host answer to the evidence fields.
   Keep the raw inputs to the WIT adapter on the override cases. */
static void address(unsigned char *t, const uint64_t *v, const Edge *e) {
  uint64_t a[5] = {v[0], 0, 0, v[1], v[2]};
  if (t[2] == 2) {
    a[0] = v[0] & 255;
    a[1] = (v[0] >> 8) & 255;
    a[2] = v[0] >> 16;
    if (e && e->field <= PROMPT_PIN) {
      a[0] = 1;
      a[1] = 2;
      a[2] = 3;
      a[e->field] = e->value;
    }
    t[11] = a[3] || (e && e->field == RUN_PIN);
    t[12] = a[4] || (e && e->field == PROMPT_PIN);
  }
  for (unsigned i = 0; i < 5; i++) field(t, i, a[i]);
  field(t, 5, t[2] == 2 && e && e->field == OFFSET ? e->value : v[3]);
  field(t, 6, v[4]);
}

static void answer_arm(unsigned char *t, unsigned i, uint64_t raw, const Edge *e) {
  const uint64_t high = UINT64_C(1) << 63;
  uint64_t original = raw;
  unsigned char tag = 1;
  if (t[2] == 2) {
    if (e && e->field == (i ? BAD_EVENTS : BAD_CURRENT)) {
      tag = 4;
      original = e->value;
    } else if (raw < high) tag = 2;
    else if (raw > high && raw <= high + 7) {
      tag = 3;
      original = raw - high;
    } else tag = 4;
  }
  t[9+i] = tag;
  field(t, 11+i, original);
}

static int destination_ok(const uint64_t *v) {
  return v[0] <= 16777215 && v[1] <= 255 && v[2] <= 255 && (v[1] || !v[2]) &&
         v[4] <= 32 && v[3] <= 65536 - v[4];
}

static int draft(const Program *p, const Edge *edge, char *call, char *answer, Coverage *cover) {
  uint64_t v[7], caller;
  unsigned char text[32], journal[120];
  for (unsigned i = 0; i < 7; i++)
    if (!number(strtok(i ? NULL : call, " \n"), &v[i])) return 0;
  if (!unhex(strtok(NULL, " \n"), text, 32) || strtok(NULL, " \n") ||
      !number(strtok(answer, " \n"), &caller)) return 0;
  const char *repeat = strtok(NULL, " \n");
  const char *changed = strtok(NULL, " \n");
  if (!repeat || !changed || strcmp(repeat, "6") || strcmp(changed, "0") ||
      !unhex(strtok(NULL, " \n"), journal, 120) || word_le(journal) != caller) return 0;
  uint64_t current = word_le(journal + 8), request = word_le(journal + 32);
  if (current > 1 || (request && request != 32)) return 0;
  if (current) {
    const char *step = strtok(NULL, " \n");
    if (!step || strcmp(step, "c:6") || word_le(journal + 16) != v[5]) return 0;
  }
  if (request) {
    const char *step = strtok(NULL, " \n");
    char expected[48];
    snprintf(expected, sizeof expected, "e:%" PRIu64 ":6", v[5]);
    if (!step || strcmp(step, expected) || word_le(journal + 40) != v[6]) return 0;
  }
  if (strtok(NULL, " \n")) return 0;

  for (unsigned char target = 0; target < 3; target++) {
    unsigned char t[224] = {0};
    t[0] = t[1] = t[3] = t[6] = 1;
    t[2] = target;
    address(t, v, edge);
    memcpy(t + 80, text, 32);
    t[18] = (unsigned char)destination_ok(v);
    t[19] = t[18];
    if (t[18])
      for (unsigned j = 0; j < v[4]; j++)
        if (text[j] < 32 || text[j] > 126) t[19] = 0;
    if (current) {
      t[7] = 1;
      answer_arm(t, 0, v[5], edge);
    }
    if (request) {
      t[8] = 2;
      answer_arm(t, 1, v[6], edge);
      field(t, 13, v[5]);
    }
    for (unsigned i = 0; i < 3; i++) {
      uint64_t flag = word_le(journal + 48 + i*8);
      if (flag > 1) return 0;
      t[14+i] = (unsigned char)flag;
    }
    if (request) t[17] = caller == 9 && t[16] ? 10 : (unsigned char)caller;
    field(t, 14, word_le(journal + 16));
    field(t, 15, word_le(journal + 40));
    field(t, 16, word_le(journal + 24));
    field(t, 17, request);
    memcpy(t + 168, journal + 72, 48);
    field(t, 24, caller);
    if (!matches(p, t, cover, 0)) {
      fprintf(stderr, "draft backend %u failed\n", (unsigned)target);
      return 0;
    }
  }
  return 1;
}

static int batch(const Batch *b, int is_draft, int prove) {
  Coverage coverage = {0};
  Coverage *cover = prove ? &coverage : NULL;
  CheckedUnit u;
  Diag d;
  Program p;
  const char *dir = is_draft ? COMPONENT : NATIVE;
  int extra = !strcmp(b->name, "edges");
  char path[160], input[1024], answer[1024], a[1024], z[1024];
  diag_init(&d);
  if (!check_unit(&u, b->source, is_draft, &d) ||
      (is_draft && !select_program(&u, extra ? "anyDraft" : b->name, &p, &d))) {
    diag_print(&d, stderr);
    close_unit(&u);
    return 0;
  }
  snprintf(path, sizeof path, "%s%s.%s", dir, b->name, is_draft ? "in" : "calls");
  FILE *in = fopen(path, "r");
  snprintf(path, sizeof path, "%s%s.answers", dir, b->name);
  FILE *out = fopen(path, "r");
  int ok = in && out && (!extra || b->count == sizeof edges / sizeof edges[0]);
  for (unsigned i = 0; ok && i < b->count; i++) {
    if (!fgets(input, sizeof input, in) || !fgets(answer, sizeof answer, out)) {
      ok = 0;
      break;
    }
    strcpy(a, input);
    strcpy(z, answer);
    ok = is_draft ? draft(&p, extra ? edges + i : NULL, a, z, cover) : scalar(&u, a, z, cover);
    if (!ok) fprintf(stderr, "%s row %u: input %sexpected %sactual refusal\n",
                     b->name, i+1, input, answer);
  }
  if (ok) ok = fgetc(in) == EOF && fgetc(out) == EOF && !ferror(in) && !ferror(out);
  if (in && fclose(in)) ok = 0;
  if (out && fclose(out)) ok = 0;
  if (ok && prove) {
    printf("%s: %u execution proofs verified\n", b->name, coverage.proofs);
    if (!is_draft && coverage.proofs != u.user.func_count * 2) ok = 0;
    if (is_draft && coverage.proofs != draft_proofs[b - drafts]) ok = 0;
  }
  if (!ok) fprintf(stderr, "failed batch %s\n", b->name);
  close_unit(&u);
  return ok;
}

int test_grid(int prove) {
  for (unsigned i = 0; i < sizeof scalars / sizeof scalars[0]; i++)
    if (!batch(scalars+i, 0, prove)) return 0;
  puts("machine: 3091 scalar cases and 3 direct IR controls on two targets");
  for (unsigned i = 0; i < sizeof drafts / sizeof drafts[0]; i++)
    if (!batch(drafts+i, 1, prove)) return 0;
  puts("machine: 2015 drafts and 24 edge controls on three targets");
  return 1;
}
