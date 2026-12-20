#include "proof/circuit.h"
#include <stdlib.h>
#include <string.h>

void circuit_free(Circuit *c) {
  free(c->end);
  free(c->values);
  free(c->matrix);
  memset(c, 0, sizeof *c);
}

static void *grow(Circuit *c, void *p, uint32_t *cap, uint32_t limit, size_t size) {
  if (*cap < limit) {
    uint32_t next = *cap ? *cap * 2 : 1024;
    void *q = realloc(p, next * size);
    if (q) {
      *cap = next;
      return q;
    }
  }
  c->failed = 1;
  return p;
}

Wire variable(Circuit *c, uint32_t value) {
  if (c->failed) return 0;
  if (c->variables == c->value_cap)
    c->values = grow(c, c->values, &c->value_cap, MAX_SIZE, sizeof *c->values);
  if (c->failed) return 0;
  c->values[c->variables++] = value;
  return 2*c->variables;
}

uint32_t assigned(const Circuit *c, Wire w) {
  if (w < 2) return w;
  uint32_t v = c->values[(w >> 1) - 1];
  return (w & 1) ? 1 - v : v;
}

static void append(Circuit *c, uint32_t slot, int32_t k) {
  if (c->failed) return;
  if (c->terms == c->term_cap)
    c->matrix = grow(c, c->matrix, &c->term_cap, 8*MAX_SIZE, sizeof *c->matrix);
  if (c->failed) return;
  Coefficient *p = c->matrix + c->terms++;
  p->slot = slot;
  p->factor = k;
}

void coefficient(Circuit *c, Wire w, int32_t k) {
  if (w & 1) append(c, 0, k);
  if (w >> 1) append(c, w >> 1, (w & 1) ? -k : k);
}

void end_form(Circuit *c) {
  if (c->failed) return;
  if (c->form == c->end_cap)
    c->end = grow(c, c->end, &c->end_cap, 4*MAX_SIZE, sizeof *c->end);
  if (c->failed) return;
  c->end[c->form++] = c->terms;
  if (!(c->form % 3) && ++c->rows >= MAX_SIZE) c->failed = 1;
}

static void linear(Circuit *c, Wire a) {
  coefficient(c, a, 1);
  end_form(c);
}

void set_equal(Circuit *c, Wire a, Wire b) {
  if (a == b) return;
  coefficient(c, a, 1);
  coefficient(c, b, -1);
  end_form(c);
  linear(c, 1);
  end_form(c);
}

Wire input_bit(Circuit *c, unsigned value) {
  Wire w = variable(c, value);
  linear(c, w);
  linear(c, w);
  linear(c, w);
  return w;
}

/* Fold constants and identical literals only. Shape must be independent
   of the assignment, even when a branch will never be taken. */
Wire both(Circuit *c, Wire a, Wire b) {
  if (!a || !b || a == (b ^ 1u)) return 0;
  if (a == b || b == 1) return a;
  if (a == 1) return b;
  Wire out = variable(c, assigned(c, a) & assigned(c, b));
  linear(c, a);
  linear(c, b);
  linear(c, out);
  return out;
}

Wire either_bit(Circuit *c, Wire a, Wire b) {
  return both(c, a ^ 1u, b ^ 1u) ^ 1u;
}

Wire parity(Circuit *c, Wire a, Wire b) {
  if (a < 2) return b ^ a;
  if (b < 2) return a ^ b;
  if ((a >> 1) == (b >> 1)) return a ^ b;
  Wire out = variable(c, assigned(c, a) ^ assigned(c, b));
  coefficient(c, a, 2);
  end_form(c);
  linear(c, b);
  coefficient(c, a, 1);
  coefficient(c, b, 1);
  coefficient(c, out, -1);
  end_form(c);
  return out;
}

Wire mux(Circuit *c, Wire test, Wire a, Wire b) {
  if (test < 2 || a == b) return test ? a : b;
  if (!a) return both(c, test ^ 1u, b);
  if (!b) return both(c, test, a);
  if (a == 1) return either_bit(c, test, b);
  if (b == 1) return either_bit(c, test ^ 1u, a);
  Wire out = variable(c, assigned(c, assigned(c, test) ? a : b));
  linear(c, test);
  coefficient(c, a, 1);
  coefficient(c, b, -1);
  end_form(c);
  coefficient(c, out, 1);
  coefficient(c, b, -1);
  end_form(c);
  return out;
}

void circuit_values(const Circuit *c, uint32_t row, uint32_t out[3]) {
  uint32_t start = row ? c->end[3*row - 1] : 0;
  for (unsigned j = 0; j < 3; j++) {
    uint32_t end = c->end[3*row + j];
    int64_t sum = 0;
    for (; start < end; start++) {
      const Coefficient *p = c->matrix + start;
      uint32_t x = p->slot ? c->values[p->slot - 1] : 1;
      sum += (int64_t)p->factor * x;
    }
    sum %= PRIME;
    out[j] = (uint32_t)(sum < 0 ? sum + PRIME : sum);
  }
}

int circuit_satisfied(const Circuit *c) {
  if (c->failed || c->form != 3*c->rows) return 0;
  for (uint32_t i = 0; i < c->rows; i++) {
    uint32_t v[3];
    circuit_values(c, i, v);
    if ((uint64_t)v[0] * v[1] % PRIME != v[2]) return 0;
  }
  return 1;
}
