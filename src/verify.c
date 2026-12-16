/* The last check before writing any bytes. This is independent of the
   proof that Nat operations on the source operands are in range. */
#include "ir.h"
#include <string.h>

#define LOCAL_LIMIT 4096u
#define BLOCK_LIMIT 96u
#define EXPR_LIMIT 32u
#define NODE_LIMIT 65536u
#define PROGRAM_LIMIT 1048576u

typedef struct {
  uint64_t bits[LOCAL_LIMIT / 64];
} Defined;

typedef struct {
  unsigned remaining;
  uint32_t locals;
} Budget;

static void mark(Defined *d, uint32_t i) {
  d->bits[i / 64] |= UINT64_C(1) << (i % 64);
}

static int valid_expr(Budget *budget, const Defined *d, const IrExpr *e, unsigned depth) {
  if (!e || !budget->remaining || depth > EXPR_LIMIT) return 0;
  budget->remaining--;
  switch (e->kind) {
  case IR_EXPR_CONST:
    return 1;
  case IR_EXPR_LOCAL:
    return e->local < budget->locals &&
      (d->bits[e->local / 64] & (UINT64_C(1) << (e->local % 64))) != 0;
  case IR_EXPR_BINARY:
    return e->op >= IR_OP_ADD && e->op <= IR_OP_OR &&
           valid_expr(budget, d, e->left, depth + 1) &&
           valid_expr(budget, d, e->right, depth + 1);
  case IR_EXPR_LOAD:
    return 0;
  }
  return 0;
}

/* The intersection after a branch contains exactly the locals that
   have a value no matter which alternative ran. Count both arms. */
static int valid_block(Budget *budget, Defined *d, IrBlock b, unsigned depth) {
  size_t i, j;
  if (depth > BLOCK_LIMIT || b.count > budget->remaining || (b.count && !b.items)) return 0;
  for (i = 0; i < b.count; i++) {
    const IrStmt *s = b.items[i];
    if (!s || !budget->remaining) return 0;
    budget->remaining--;
    if (s->kind == IR_STMT_RETURN)
      return !depth && i + 1 == b.count && valid_expr(budget, d, s->expr, 0);
    if (s->kind == IR_STMT_SET) {
      if (s->local >= budget->locals || !valid_expr(budget, d, s->expr, 0)) return 0;
      mark(d, s->local);
    } else if (s->kind == IR_STMT_IF) {
      Defined other = *d;
      if (!valid_expr(budget, d, s->expr, 0) ||
          !valid_block(budget, d, s->body, depth + 1) ||
          !valid_block(budget, &other, s->otherwise, depth + 1)) return 0;
      for (j = 0; j < LOCAL_LIMIT / 64; j++) d->bits[j] &= other.bits[j];
    } else return 0;
  }
  return depth != 0;
}

int ir_valid(const IrProgram *p) {
  size_t i, j, total = 0;
  if (!p || p->func_count > 1024 || (p->func_count && !p->funcs)) return 0;
  for (i = 0; i < p->func_count; i++) {
    const IrFunc *f = p->funcs + i;
    Budget b = {NODE_LIMIT, f->local_count};
    Defined d = {{0}};
    if (!f->name || !*f->name || f->param_count > 16 || f->param_count > f->local_count ||
        f->local_count > LOCAL_LIMIT || (f->param_count && !f->params) ||
        (f->result != IR_SCALAR_FLAG && f->result != IR_SCALAR_NAT)) return 0;
    for (j = 0; f->name[j]; j++) {
      unsigned char c = (unsigned char)f->name[j];
      if (j >= 255 || c < 0x21 || c > 0x7E) return 0;
    }
    for (j = 0; j < i; j++) if (!strcmp(p->funcs[j].name, f->name)) return 0;
    for (j = 0; j < f->param_count; j++) {
      if (f->params[j] != IR_SCALAR_FLAG && f->params[j] != IR_SCALAR_NAT) return 0;
      mark(&d, (uint32_t)j);
    }
    if (!valid_block(&b, &d, f->body, 0)) return 0;
    total += NODE_LIMIT - b.remaining;
    if (total > PROGRAM_LIMIT) return 0;
  }
  return 1;
}
