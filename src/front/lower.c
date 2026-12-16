/* Lower the same closed scalar syntax used by eval. A checked result
   exists only in its success arm. No IR value carries a latent trap. */
#include "front/check.h"
#include "front/lower.h"
#include <string.h>

typedef struct {
  const IrStmt **items;
  size_t n, cap;
} Block;

typedef struct {
  const IrExpr *value;
  int flag, index;
} Local;

typedef struct {
  Machine *m;
  uint32_t locals, count;
  Local env[ENTRY_PARAMS_MAX + MAX_NORMAL_DEPTH + 1];
} Builder;

static int refuse(Builder *b, const char *why) {
  return diag_fail(b->m->diag, "SAFETY_LOWER", b->m->def, "%s", why);
}

static void *alloc(Builder *b, size_t size) {
  void *p = arena_alloc(b->m->arena, size);
  if (!p) diag_fail(b->m->diag, "OOM", b->m->def, "no room for scalar IR");
  return p;
}

static IrBlock block(Block buf) {
  IrBlock result = {buf.items, buf.n};
  return result;
}

static int emit(Builder *b, Block *buf, IrStmtKind kind, uint32_t dest,
                const IrExpr *expr, const Block *yes, const Block *no) {
  if (!expr) return 0;
  if (buf->n == buf->cap) {
    size_t cap = buf->cap ? 2 * buf->cap : 4;
    const IrStmt **items = alloc(b, cap * sizeof *items);
    if (!items) return 0;
    if (buf->n) memcpy(items, buf->items, buf->n * sizeof *items);
    buf->cap = cap;
    buf->items = items;
  }
  IrStmt *stmt = alloc(b, sizeof *stmt);
  if (!stmt) return 0;
  stmt->kind = kind;
  stmt->local = dest;
  stmt->expr = expr;
  if (yes) stmt->body = block(*yes);
  if (no) stmt->otherwise = block(*no);
  buf->items[buf->n++] = stmt;
  return 1;
}

static const IrExpr *literal(Builder *b, uint64_t word) {
  IrExpr *e = alloc(b, sizeof *e);
  if (e) {
    e->kind = IR_EXPR_CONST;
    e->value = word;
  }
  return e;
}

static const IrExpr *local(Builder *b, uint32_t slot) {
  IrExpr *e = alloc(b, sizeof *e);
  if (e) {
    e->kind = IR_EXPR_LOCAL;
    e->local = slot;
  }
  return e;
}

static const IrExpr *binary(Builder *b, IrOp op, const IrExpr *x, const IrExpr *y) {
  if (!x || !y) return NULL;
  IrExpr *e = alloc(b, sizeof *e);
  if (e) {
    e->kind = IR_EXPR_BINARY;
    e->op = op;
    e->left = x;
    e->right = y;
  }
  return e;
}

/* Each intermediate has one definition. Leave only leaves as operands. */
static const IrExpr *save(Builder *b, Block *buf, const IrExpr *e) {
  uint32_t slot = b->locals++;
  if (!emit(b, buf, IR_STMT_SET, slot, e, NULL, NULL)) return NULL;
  return local(b, slot);
}

static const IrExpr *lower(Builder *b, Block *buf, const Core *t, int flag);

static const IrExpr *branch(Builder *b, Block *buf, const Core *t, int flag) {
  const Core *const *a = t->args;
  Block yes = {0}, no = {0};
  const IrExpr *test, *left, *right;
  uint32_t slot = b->locals++;
  if (t->argc != 3 || !a) {
    refuse(b, "invalid branch expression");
    return NULL;
  }
  if (t->op == OP_FLAG_IF) {
    test = lower(b, buf, a[0], 1);
    left = lower(b, &yes, a[1], flag);
    right = lower(b, &no, a[2], flag);
  } else {
    /* scalar_bounds checked the shape of the option and its handler.
       Compute each argument once. The test selects the failure value. */
    const Core *op = a[2];
    if (!op || op->kind != CORE_OP || op->argc != 2 || !op->args ||
        !a[1] || a[1]->kind != CORE_LAM) {
      refuse(b, "invalid option branch");
      return NULL;
    }
    const IrExpr *x = lower(b, buf, op->args[0], 0);
    const IrExpr *y = lower(b, buf, op->args[1], 0);
    IrOp success = IR_OP_ADD;
    int index = op->op == OP_CHECK_FIN;
    if (op->op == OP_CHECK_ADD) {
      test = binary(b, IR_OP_ADD_CARRY, x, y);
      success = IR_OP_ADD;
    } else if (op->op == OP_CHECK_MUL) {
      test = binary(b, IR_OP_MUL_CARRY, x, y);
      success = IR_OP_MUL;
    } else if (index) {
      test = binary(b, IR_OP_LE, x, y);
    } else if (op->op == OP_CHECK_DIV) {
      test = binary(b, IR_OP_EQ, y, literal(b, 0));
      success = IR_OP_DIV;
    } else {
      refuse(b, "unsupported checked operation");
      return NULL;
    }
    left = lower(b, &yes, a[0], flag);
    const IrExpr *value = index ? y : save(b, &no, binary(b, success, x, y));
    if (!value) return NULL;
    if (b->count >= sizeof b->env / sizeof *b->env) {
      refuse(b, "scalar environment too deep");
      return NULL;
    }
    b->env[b->count].value = value;
    b->env[b->count].index = index;
    b->env[b->count++].flag = 0;
    right = lower(b, &no, a[1]->b, flag);
    b->count--;
  }
  if (!emit(b, &yes, IR_STMT_SET, slot, left, NULL, NULL) ||
      !emit(b, &no, IR_STMT_SET, slot, right, NULL, NULL) ||
      !emit(b, buf, IR_STMT_IF, 0, test, &yes, &no)) return NULL;
  return local(b, slot);
}

static const IrExpr *lower(Builder *b, Block *buf, const Core *t, int flag) {
  if (b->m->diag->set) return NULL;
  if (t->kind == CORE_VAR && t->index < b->count) {
    const Local *v = &b->env[b->count - 1 - t->index];
    if (!v->index && v->flag == flag) return v->value;
  }
  if (t->kind == CORE_NAT && !flag) return literal(b, t->nat);
  if (t->kind == CORE_OP) {
    Op op = t->op;
    if (op == OP_INDEX && !flag && t->argc == 1 && t->args && t->args[0] &&
        t->args[0]->kind == CORE_VAR && t->args[0]->index < b->count) {
      const Local *v = &b->env[b->count - 1 - t->args[0]->index];
      if (v->index) return v->value;
    }
    if (!t->argc && flag && (op == OP_FLAG_YES || op == OP_FLAG_NO))
      return literal(b, op == OP_FLAG_YES);
    if (op == OP_FLAG_IF || op == OP_OPTION_ELIM) return branch(b, buf, t, flag);
    if (t->argc == 2 && t->args &&
        ((!flag && (op == OP_NAT_ADD || op == OP_NAT_MUL || op == OP_NAT_DIV || op == OP_NAT_SUB)) ||
         (flag && (op == OP_NAT_EQ || op == OP_NAT_LE)))) {
      const IrExpr *x = lower(b, buf, t->args[0], 0);
      const IrExpr *y = lower(b, buf, t->args[1], 0);
      IrOp ir = op == OP_NAT_ADD ? IR_OP_ADD : op == OP_NAT_MUL ? IR_OP_MUL :
                op == OP_NAT_DIV ? IR_OP_DIV : op == OP_NAT_SUB ? IR_OP_SUB :
                op == OP_NAT_EQ ? IR_OP_EQ : IR_OP_LE;
      return save(b, buf, binary(b, ir, x, y));
    }
  }
  refuse(b, "unbound variable or wrong scalar type");
  return NULL;
}

static int lower_entry(Machine *m, const DefInfo *def, IrFunc *fn) {
  const Entry *sig = def->entry;
  Builder b = {0};
  Block buf = {0};
  b.m = m;
  m->def = def->name;
  if (sig->param_count > ENTRY_PARAMS_MAX) return refuse(&b, "too many parameters");
  if (!scalar_bounds(m, def->residual)) return 0;
  IrScalar *params = alloc(&b, (sig->param_count + 1u) * sizeof *params);
  if (!params) return 0;
  b.count = b.locals = sig->param_count;
  for (uint32_t j = 0; j < b.count; j++) {
    params[j] = sig->param_flag[j] ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
    b.env[j].flag = sig->param_flag[j];
    b.env[j].value = local(&b, j);
    if (!b.env[j].value) return 0;
  }
  const IrExpr *result = lower(&b, &buf, def->residual, sig->result_flag);
  if (!emit(&b, &buf, IR_STMT_RETURN, 0, result, NULL, NULL)) return 0;
  fn->name = def->name;
  fn->params = params;
  fn->param_count = sig->param_count;
  fn->result = sig->result_flag ? IR_SCALAR_FLAG : IR_SCALAR_NAT;
  fn->local_count = b.locals;
  fn->body = block(buf);
  IrProgram single = {fn, 1};
  if (!ir_valid(&single)) return refuse(&b, "invalid or oversized scalar entry");
  return 1;
}

int lower_program(Machine *m, IrProgram *prog) {
  IrFunc *functions;
  IrProgram tmp = {0};
  *prog = tmp;
  if (m->diag->set) return 0;
  functions = arena_alloc(m->arena, ((size_t)m->def_count + 1u) * sizeof *functions);
  if (!functions) return diag_fail(m->diag, "OOM", m->def, "no room for IR");
  tmp.funcs = functions;
  for (uint32_t i = 0; i < m->def_count; i++) {
    if (!m->defs[i].entry) continue;
    if (!lower_entry(m, m->defs + i, functions + tmp.func_count)) return 0;
    tmp.func_count++;
  }
  m->def = NULL;
  if (!ir_valid(&tmp))
    return diag_fail(m->diag, "SAFETY_LOWER", m->def, "invalid or oversized scalar program");
  *prog = tmp;
  return 1;
}

static void print_expr(FILE *out, const IrExpr *e) {
  static const char *const names[] = {
    "add", "sub", "mul", "div_safe", "eq", "le", "add_carry", "mul_carry", "or"
  };
  if (e->kind == IR_EXPR_LOCAL) fprintf(out, "l%u", e->local);
  else if (e->kind == IR_EXPR_CONST) fprintf(out, "%llu", (unsigned long long)e->value);
  else {
    fprintf(out, "%s(", names[e->op]);
    print_expr(out, e->left);
    fputs(", ", out);
    print_expr(out, e->right);
    fputc(')', out);
  }
}

static void print_block(FILE *out, IrBlock buf, int indent) {
  for (size_t i = 0; i < buf.count; i++) {
    const IrStmt *s = buf.items[i];
    fprintf(out, "%*s", indent, "");
    if (s->kind == IR_STMT_SET) fprintf(out, "l%u := ", s->local);
    else fputs(s->kind == IR_STMT_IF ? "if " : "return ", out);
    print_expr(out, s->expr);
    if (s->kind == IR_STMT_IF) {
      fputs(" {\n", out);
      print_block(out, s->body, indent + 2);
      fprintf(out, "%*s} else {\n", indent, "");
      print_block(out, s->otherwise, indent + 2);
      fprintf(out, "%*s}", indent, "");
    }
    fputc('\n', out);
  }
}

static const char *scalar(IrScalar t) {
  return t == IR_SCALAR_FLAG ? "flag" : "nat";
}

void ir_print(const IrProgram *prog, FILE *out) {
  if (!ir_valid(prog)) return;
  for (size_t i = 0; i < prog->func_count; i++) {
    const IrFunc *fn = prog->funcs + i;
    fprintf(out, "func %s (", fn->name);
    for (size_t j = 0; j < fn->param_count; j++)
      fprintf(out, "%s%s", j ? ", " : "", scalar(fn->params[j]));
    fprintf(out, ") -> %s, %u locals\n", scalar(fn->result), fn->local_count);
    print_block(out, fn->body, 2);
  }
}
