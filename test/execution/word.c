#include "proof/circuit.h"
#include "proof/sponge.h"

#include <inttypes.h>

static uint64_t expected(IrOp op, uint64_t x, uint64_t y) {
  switch (op) {
    case IR_OP_ADD: return x + y;
    case IR_OP_SUB: return x < y ? 0 : x - y;
    case IR_OP_MUL: return x * y;
    case IR_OP_DIV: return y ? x / y : x;
    case IR_OP_EQ: return x == y;
    case IR_OP_LE: return x <= y;
    case IR_OP_ADD_CARRY: return UINT64_MAX - x < y;
    case IR_OP_MUL_CARRY: return y && x > UINT64_MAX / y;
    case IR_OP_OR: return x | y;
  }
  return 0;
}

static int one_word(IrOp op, uint64_t x, uint64_t y, int change) {
  Circuit c = {0};
  unsigned char buf[16];
  put_le(buf, x, 8);
  put_le(buf + 8, y, 8);
  Word a = read_bits(&c, buf, 64);
  Word b = read_bits(&c, buf + 8, 64);
  Word w = operation(&c, op, a, b);
  uint64_t answer = expected(op, x, y);
  same_word(&c, w, literal(answer));
  int ok = circuit_satisfied(&c);
  if (change && ok) {
    for (uint32_t j = 0; j < c.variables; j++) {
      uint32_t saved = c.values[j];
      c.values[j] = j < 128 ? 2 : saved ^ 1u;
      if (circuit_satisfied(&c)) {
        fprintf(stderr, "op %d accepted changed slot %u\n", (int)op, j);
        ok = 0;
        break;
      }
      c.values[j] = saved;
    }
  }
  if (!ok) fprintf(stderr, "op %d on %" PRIu64 " and %" PRIu64 ", expected %" PRIu64 "\n",
                   (int)op, x, y, answer);
  circuit_free(&c);
  return ok;
}

static void forward_solve(Circuit *c, uint32_t rows, uint32_t after_slot) {
  for (uint32_t row = 0; row < rows; row++) {
    uint32_t s0 = row ? c->end[3*row - 1] : 0;
    uint32_t s1 = c->end[3*row + 1];
    uint32_t s2 = c->end[3*row + 2];
    uint32_t max_ab = 0;
    for (uint32_t k = s0; k < s1; k++)
      if (c->matrix[k].slot > max_ab) max_ab = c->matrix[k].slot;
    uint32_t target = 0;
    int32_t factor = 0;
    for (uint32_t k = s1; k < s2; k++) {
      uint32_t slot = c->matrix[k].slot;
      if (slot > max_ab && slot > after_slot) {
        target = slot;
        factor = c->matrix[k].factor;
      }
    }
    if (!target || (factor != 1 && factor != -1)) continue;
    c->values[target - 1] = 0;
    uint32_t v[3];
    circuit_values(c, row, v);
    uint32_t prod = (uint32_t)((uint64_t)v[0] * v[1] % PRIME);
    c->values[target - 1] = factor == 1
      ? (prod >= v[2] ? prod - v[2] : prod + PRIME - v[2])
      : (v[2] >= prod ? v[2] - prod : v[2] + PRIME - prod);
  }
}

static int div_remainder_case(uint64_t x, uint64_t y) {
  Circuit c = {0};
  unsigned char buf[16];
  put_le(buf, x, 8);
  put_le(buf + 8, y, 8);
  Word a = read_bits(&c, buf, 64);
  Word b = read_bits(&c, buf + 8, 64);
  Word w = operation(&c, IR_OP_DIV, a, b);
  uint32_t div_rows = c.rows;
  int ok = circuit_satisfied(&c);
  same_word(&c, w, literal(0));
  uint32_t q_slot = (w.bit[0] >> 1) - 1;
  uint32_t r_slot = q_slot + 64;
  uint32_t p_slot = r_slot + 64;
  if (ok && (c.values[q_slot] != 1 || c.values[r_slot + 1] != 0 || c.values[p_slot] != 2))
    ok = 0;
  if (ok) {
    c.values[q_slot] = 0;
    c.values[r_slot + 1] = 1;
    c.values[p_slot] = 0;
    forward_solve(&c, div_rows, p_slot + 64);
    for (uint32_t i = 0; i < c.rows; i++) {
      uint32_t v[3];
      circuit_values(&c, i, v);
      int holds = (uint64_t)v[0] * v[1] % PRIME == v[2];
      if (i == div_rows - 1 ? holds : !holds) {
        fprintf(stderr, "div bound row %u mismatch on %" PRIu64 " / %" PRIu64 "\n", i, x, y);
        ok = 0;
        break;
      }
    }
    if (ok && circuit_satisfied(&c)) ok = 0;
  }
  circuit_free(&c);
  return ok;
}

static int hint_booleanity(void) {
  Circuit c = {0};
  unsigned char buf[16];
  put_le(buf, 2, 8);
  put_le(buf + 8, 1, 8);
  Word a = read_bits(&c, buf, 64);
  Word b = read_bits(&c, buf + 8, 64);
  Word w = operation(&c, IR_OP_MUL, a, b);
  uint32_t s0 = (w.bit[0] >> 1) - 1;
  uint32_t s1 = (w.bit[1] >> 1) - 1;
  int ok = circuit_satisfied(&c) && c.values[s0] == 0 && c.values[s1] == 1;
  if (ok) {
    c.values[s0] = 2;
    c.values[s1] = 0;
    if (circuit_satisfied(&c)) ok = 0;
  }
  circuit_free(&c);
  if (!ok) return 0;

  put_le(buf, 255, 8);
  put_le(buf + 8, 4, 8);
  a = read_bits(&c, buf, 64);
  b = read_bits(&c, buf + 8, 64);
  w = operation(&c, IR_OP_MUL, a, b);
  same_word(&c, w, literal(1020));
  uint32_t carry0 = (w.bit[0] >> 1) - 1 + 8;
  ok = circuit_satisfied(&c) && c.values[carry0] == 1 && c.values[carry0 + 1] == 1;
  if (ok) {
    c.values[carry0] = 3;
    c.values[carry0 + 1] = 0;
    if (circuit_satisfied(&c)) ok = 0;
  }
  circuit_free(&c);
  return ok;
}

int test_words(void) {
  static const uint64_t v[] = {
    0, 1, 2, 255, 256, 257, UINT32_MAX, UINT64_C(1) << 32, (UINT64_C(1) << 32) + 1,
    INT64_MAX, UINT64_C(1) << 63, UINT64_MAX - 1, UINT64_MAX
  };
  for (int op = IR_OP_ADD; op <= IR_OP_OR; op++)
    for (unsigned i = 0; i < sizeof v / sizeof v[0]; i++)
      for (unsigned j = 0; j < sizeof v / sizeof v[0]; j++)
        if (!one_word((IrOp)op, v[i], v[j], i == 12 && j == 8)) return 0;
  return div_remainder_case(2, 2) && div_remainder_case(3, 2) && hint_booleanity();
}
