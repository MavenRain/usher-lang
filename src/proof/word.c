#include "proof/circuit.h"
#include <stdlib.h>

Word literal(uint64_t n) {
  Word w;
  for (unsigned i = 0; i < 64; i++) w.bit[i] = (Wire)((n >> i) & 1u);
  return w;
}

Word read_bits(Circuit *c, const unsigned char *bytes, unsigned count) {
  Word w = {{0}};
  for (unsigned i = 0; i < count; i++)
    w.bit[i] = input_bit(c, bytes ? ((unsigned)bytes[i/8] >> (i%8)) & 1u : 0);
  return w;
}

Word field_bits(Word x, unsigned start, unsigned count) {
  Word w = {{0}};
  for (unsigned i = 0; i < count; i++) w.bit[i] = x.bit[start+i];
  return w;
}

Word boolean(Wire w) {
  Word a = {{0}};
  a.bit[0] = w;
  return a;
}

Wire nonzero(Circuit *c, Word x) {
  Wire nz = 0;
  for (unsigned i = 0; i < 64; i++) nz = either_bit(c, nz, x.bit[i]);
  return nz;
}

Wire equal_word(Circuit *c, Word a, Word b) {
  Wire eq = 1;
  for (unsigned i = 0; i < 64; i++)
    eq = both(c, eq, parity(c, a.bit[i], b.bit[i]) ^ 1u);
  return eq;
}

Wire at_most(Circuit *c, Word a, Word b) {
  Wire le = 1;
  for (unsigned i = 0; i < 64; i++)
    le = mux(c, parity(c, a.bit[i], b.bit[i]), b.bit[i], le);
  return le;
}

Word choose_word(Circuit *c, Wire test, Word a, Word b) {
  Word w;
  for (unsigned i = 0; i < 64; i++) w.bit[i] = mux(c, test, a.bit[i], b.bit[i]);
  return w;
}

void same_word(Circuit *c, Word a, Word b) {
  for (unsigned i = 0; i < 64; i++) set_equal(c, a.bit[i], b.bit[i]);
}

static Word addition(Circuit *c, IrOp op, Word x, Word y) {
  Word w;
  Wire sub = op == IR_OP_SUB, carry = sub;
  for (unsigned i = 0; i < 64; i++) {
    Wire a = x.bit[i], b = y.bit[i] ^ sub;
    Wire p = parity(c, a, b);
    w.bit[i] = parity(c, p, carry);
    carry = mux(c, p, carry, a);
  }
  if (sub) return choose_word(c, carry, w, literal(0));
  if (op == IR_OP_ADD_CARRY) return boolean(carry);
  return w;
}

static uint64_t value(const Circuit *c, const Wire *x, unsigned count) {
  uint64_t n = 0;
  for (unsigned i = 0; i < count; i++) n |= (uint64_t)assigned(c, x[i]) << i;
  return n;
}

static void hint(Circuit *c, Wire *dest, uint64_t n, unsigned count) {
  for (unsigned i = 0; i < count; i++)
    dest[i] = input_bit(c, (unsigned)((n >> i) & 1));
}

static void packed(Circuit *c, const Wire *bits, unsigned n, int32_t scale) {
  for (unsigned i = 0; i < n; i++) coefficient(c, bits[i], scale * (1 << i));
}

/* Constrain x*y+extra to the two result words in base 256. On division
   both words are given. On multiplication assign the product bits.
   All intermediate column totals are below the characteristic. */
static void product(Circuit *c, Word x, Word y, Word extra,
                    Word *low, Word *high, int assign) {
  Wire partial[8][8], carry[12] = {0};
  for (unsigned i = 0; i < 8; i++) {
    for (unsigned j = 0; j < 8; j++) {
      const Wire *a = x.bit + i*8, *b = y.bit + j*8;
      uint32_t v = (uint32_t)(value(c, a, 8) * value(c, b, 8));
      partial[i][j] = variable(c, v);
      packed(c, a, 8, 1);
      end_form(c);
      packed(c, b, 8, 1);
      end_form(c);
      coefficient(c, partial[i][j], 1);
      end_form(c);
    }
  }
  for (unsigned col = 0; col < 16; col++) {
    Wire *out = (col < 8 ? low->bit : high->bit) + (col%8)*8;
    uint64_t sum = value(c, carry, 12);
    Wire next[12] = {0};
    for (unsigned i = 0; i < 8; i++)
      if (i <= col && col - i < 8) sum += assigned(c, partial[i][col-i]);
    if (col < 8) sum += value(c, extra.bit + 8*col, 8);
    if (assign) hint(c, out, sum, 8);
    if (col < 15) hint(c, next, sum >> 8, 12);

    packed(c, carry, 12, 1);
    for (unsigned i = 0; i < 8; i++)
      if (i <= col && col - i < 8) coefficient(c, partial[i][col-i], 1);
    if (col < 8) packed(c, extra.bit + 8*col, 8, 1);
    packed(c, out, 8, -1);
    packed(c, next, 12, -256);
    end_form(c);
    coefficient(c, 1, 1);
    end_form(c);
    end_form(c);
    for (unsigned i = 0; i < 12; i++) carry[i] = next[i];
  }
}

static Word quotient(Circuit *c, Word x, Word y) {
  Word d = choose_word(c, nonzero(c, y), y, literal(1));
  Word q, r, high = literal(0);
  uint64_t a = value(c, x.bit, 64), b = value(c, d.bit, 64);
  if (!b) {
    c->failed = 1;
    return high;
  }
  hint(c, q.bit, a / b, 64);
  hint(c, r.bit, a % b, 64);
  product(c, d, q, r, &x, &high, 0);
  set_equal(c, at_most(c, d, r), 0);
  return q;
}

Word operation(Circuit *c, IrOp op, Word x, Word y) {
  Word lo, hi;
  switch (op) {
    case IR_OP_ADD: case IR_OP_SUB: case IR_OP_ADD_CARRY: return addition(c, op, x, y);
    case IR_OP_MUL: case IR_OP_MUL_CARRY:
      product(c, x, y, literal(0), &lo, &hi, 1);
      if (op == IR_OP_MUL_CARRY) return boolean(nonzero(c, hi));
      return lo;
    case IR_OP_DIV: return quotient(c, x, y);
    case IR_OP_EQ: return boolean(equal_word(c, x, y));
    case IR_OP_LE: return boolean(at_most(c, x, y));
    case IR_OP_OR:
      for (unsigned i = 0; i < 64; i++) lo.bit[i] = either_bit(c, x.bit[i], y.bit[i]);
      return lo;
  }
  c->failed = 1;
  return literal(0);
}

static Word evaluate(Circuit *c, const Word *locals, const IrExpr *e) {
  if (e->kind == IR_EXPR_CONST) return literal(e->value);
  if (e->kind == IR_EXPR_LOCAL) return locals[e->local];
  Word x = evaluate(c, locals, e->left);
  Word y = evaluate(c, locals, e->right);
  return operation(c, e->op, x, y);
}

/* The lowering allocates fresh locals. Only the final assignments of
   sibling arms share a slot. Run both total expressions, then select. */
static Word translate(Circuit *c, Word *locals, IrBlock b) {
  for (size_t i = 0; i < b.count; i++) {
    const IrStmt *s = b.items[i];
    Word w = evaluate(c, locals, s->expr);
    if (s->kind == IR_STMT_RETURN) return w;
    if (s->kind == IR_STMT_SET) {
      locals[s->local] = w;
    } else {
      IrBlock l = s->body, r = s->otherwise;
      if (!l.count || !r.count || l.items[l.count-1]->kind != IR_STMT_SET ||
          r.items[r.count-1]->kind != IR_STMT_SET ||
          l.items[l.count-1]->local != r.items[r.count-1]->local) {
        c->failed = 1;
        break;
      }
      uint32_t slot = l.items[l.count-1]->local;
      translate(c, locals, l);
      Word yes = locals[slot];
      translate(c, locals, r);
      locals[slot] = choose_word(c, nonzero(c, w), yes, locals[slot]);
    }
  }
  return literal(0);
}

Word invoke(Circuit *c, const IrFunc *f, const Word *args) {
  Word *locals = calloc((size_t)f->local_count + 1, sizeof *locals);
  if (!locals) {
    c->failed = 1;
    return literal(0);
  }
  for (size_t i = 0; i < f->param_count; i++) locals[i] = args[i];
  Word result = translate(c, locals, f->body);
  free(locals);
  return result;
}
