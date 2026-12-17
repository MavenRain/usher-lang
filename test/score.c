/* Closed Q6 checks. Inputs are big-endian words on the wire. */
#include "cube/score.h"
#include <stdint.h>
#include <stdio.h>

static unsigned checks, failures;

static void expect(const char *case_name, const uint16_t *q, size_t qn,
                   const uint16_t *d, size_t dn, int valid, int want) {
  int got = 10001;
  int ok = q15_similarity(q, qn, d, dn, &got);
  checks++;
  if (ok != valid || (valid && got != want)) {
    fprintf(stderr, "%s expected valid=%d score=%d, got valid=%d score=%d\n",
            case_name, valid, want, ok, got);
    failures++;
  }
}

static void signed_case(const char *label, const uint16_t *d, int score) {
  const uint16_t q[] = {1, 0, 0, 0, 0};
  const uint16_t minus[] = {65535, 0, 0, 0, 0};
  expect(label, q, 5, d, 5, 1, score);
  expect(label, minus, 5, d, 5, 1, -score);
  expect(label, d, 5, minus, 5, 1, -score);
}

/* An independent certificate for a returned score. Split products in
   base 10000 and check membership in the requested rounding interval. */
typedef struct { uint32_t d[10]; } Decimal;

static Decimal decimal_product(uint64_t a, uint64_t b) {
  Decimal r = {{0}};
  for (unsigned i = 0; i < 5; i++, a /= 10000) {
    uint64_t t = b;
    for (unsigned j = 0; j < 5; j++, t /= 10000)
      r.d[i+j] += (uint32_t)((a % 10000) * (t % 10000));
  }
  for (unsigned i = 0; i < 9; i++) {
    r.d[i+1] += r.d[i] / 10000;
    r.d[i] %= 10000;
  }
  return r;
}

static int side(Decimal n, uint64_t u, uint64_t v, unsigned k) {
  Decimal bound = decimal_product(u * k, v * k);
  for (unsigned i = 10; i; i--)
    if (n.d[i-1] != bound.d[i-1]) return n.d[i-1] > bound.d[i-1] ? 1 : -1;
  return 0;
}

static int64_t signed_word(uint16_t x) {
  return (int64_t)(x ^ 0x8000u) - 32768;
}

static int nearest(const uint16_t *x, const uint16_t *y, size_t n, int score) {
  int64_t p = 0;
  uint64_t u = 0, v = 0;
  for (size_t i = 0; i < n; i++) {
    int64_t a = signed_word(x[i]), b = signed_word(y[i]);
    p += a * b;
    u += (uint64_t)(a * a);
    v += (uint64_t)(b * b);
  }
  if (score < -10000 || score > 10000 || (score && ((score < 0) != (p < 0)))) return 0;
  unsigned k = (unsigned)(score < 0 ? -score : score);
  uint64_t twice = (uint64_t)(p < 0 ? -p : p) * 20000;
  Decimal num = decimal_product(twice, twice);
  int lo = k ? side(num, u, v, 2 * k - 1) : 1;
  int hi = side(num, u, v, 2 * k + 1);
  return (lo > 0 && hi < 0) || (!(k & 1) && (!lo || !hi));
}

static uint16_t draw(uint32_t *state) {
  *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
  return (uint16_t)(*state >> 16);
}

int main(void) {
  /* The first three documents each have squared norm 400000000.
     Perturb the last square to move to either side of 1.5. */
  const uint16_t half[] = {1, 19999, 198, 25, 13};
  const uint16_t odd[] = {3, 19999, 197, 34, 5};
  const uint16_t even[] = {5, 19999, 197, 34, 3};
  const uint16_t below[] = {3, 19999, 197, 34, 6};
  const uint16_t above[] = {3, 19999, 197, 34, 4};
  const uint16_t axis[] = {1, 0}, ortho[] = {0, 32768}, diagonal[] = {32767, 32767};
  const uint16_t orthogonal[] = {1, 65535}, ratio[] = {3, 4};
  static uint16_t x[4097], y[4097];
  signed_case("tie at zero", half, 0);
  signed_case("odd tie", odd, 2);
  signed_case("even tie", even, 2);
  signed_case("below midpoint", below, 1);
  signed_case("above midpoint", above, 2);
  expect("zero", axis, 2, ortho, 2, 1, 0);
  expect("cancel", diagonal, 2, orthogonal, 2, 1, 0);
  expect("irrational", axis, 2, diagonal, 2, 1, 7071);
  expect("rational", axis, 2, ratio, 2, 1, 6000);
  expect("empty", x, 0, y, 0, 0, 0);
  expect("query norm", x, 2, axis, 2, 0, 0);
  expect("document norm", axis, 2, y, 2, 0, 0);
  expect("lengths", axis, 1, ratio, 2, 0, 0);
  expect("no query", NULL, 2, axis, 2, 0, 0);
  expect("no document", axis, 2, NULL, 2, 0, 0);
  checks++;
  if (q15_similarity(axis, 2, axis, 2, NULL)) return 1;
  /* Repeating both vectors and scaling the query leave the tie
     unchanged. The two products compared for equality need wide limbs. */
  for (size_t i = 0; i < 4000; i++) {
    x[i] = i % 5 ? 0 : 32768;
    y[i] = odd[i % 5];
  }
  expect("wide exact tie", x, 4000, y, 4000, 1, -2);
  y[3999]++;
  expect("wide lower", x, 4000, y, 4000, 1, -1);
  y[3999] -= 2;
  expect("wide upper", x, 4000, y, 4000, 1, -2);
  for (size_t i = 0; i < 4097; i++) {
    x[i] = 32768;
    y[i] = 32767;
  }
  expect("too long", x, 4097, y, 4097, 0, 0);
  expect("one", x, 1, y, 1, 1, -10000);
  expect("positive limit", x, 4096, x, 4096, 1, 10000);
  expect("negative limit", x, 4096, y, 4096, 1, -10000);
  /* Both sides of the midpoint comparison exceed 2^112 here. */
  y[0] = 65535;
  expect("wide midpoint", x, 4096, y, 4096, 1, -9999);
  for (size_t i = 0; i < 2048; i++) y[i] = 32768;
  expect("wide cancellation", x, 4096, y, 4096, 1, 0);
  uint32_t state = 20261216;
  for (unsigned trial = 0; trial < 4096; trial++) {
    size_t n = trial + 1;
    int score = 10001;
    for (size_t j = 0; j < n; j++) {
      x[j] = draw(&state);
      y[j] = draw(&state);
    }
    checks++;
    if (!q15_similarity(x, n, y, n, &score) || !nearest(x, y, n, score)) {
      fprintf(stderr, "wrong rounding interval at dimension %u, got %d\n", trial + 1, score);
      return 1;
    }
  }
  if (failures) return 1;
  printf("Q6: %u exact score checks\n", checks);
  return 0;
}
