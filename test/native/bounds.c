/* Reach the last local and scratch word together. The raw IR defines
   division by a zero operand defensively. This test bypasses the
   source checker only to exercise that writer case. */
#include <string.h>
#include "c11.h"
#include "target.h"

static int reject(const IrProgram *p) {
  Diag d;
  diag_init(&d);
  FILE *c = tmpfile(), *wasm = tmpfile(), *err = tmpfile();
  int ok = c && wasm && err && !write_c11(p, NULL, NULL, c, &d) &&
           d.set && !strcmp(d.code, "SAFETY_LOWER") && ftell(c) == 0 &&
           !target_write(p, TARGET_PART_MAIN, wasm, err) && ftell(wasm) == 0;
  if (c && fclose(c)) ok = 0;
  if (wasm && fclose(wasm)) ok = 0;
  if (err && fclose(err)) ok = 0;
  return ok;
}

int main(void) {
  IrExpr input = {.kind = IR_EXPR_LOCAL}, last = {.kind = IR_EXPR_LOCAL, .local = 4095};
  IrExpr one = {.kind = IR_EXPR_CONST, .value = 1}, max = {.kind = IR_EXPR_CONST, .value = UINT64_MAX};
  IrExpr sum[34] = {{0}};
  sum[0].kind = IR_EXPR_CONST;
  for (unsigned i = 1; i <= 33; i++) {
    sum[i].kind = IR_EXPR_BINARY;
    sum[i].op = IR_OP_ADD;
    sum[i].left = &one;
    sum[i].right = &sum[i - 1];
  }
  IrExpr div = {.kind = IR_EXPR_BINARY, .op = IR_OP_DIV, .left = &max, .right = &sum[0]};
  IrStmt yes = {.kind = IR_STMT_SET, .local = 4095, .expr = &sum[32]};
  IrStmt no = {.kind = IR_STMT_SET, .local = 4095, .expr = &div};
  IrStmt ret = {.kind = IR_STMT_RETURN, .expr = &last};
  IrStmt branches[97] = {{0}};
  const IrStmt *otherwise = &no, *level[98] = {&yes};
  for (unsigned i = 0; i < 97; i++) {
    branches[i].kind = IR_STMT_IF;
    branches[i].expr = &input;
    branches[i].body = (IrBlock){&level[i], 1};
    branches[i].otherwise = (IrBlock){&otherwise, 1};
    level[i + 1] = &branches[i];
  }
  const IrStmt *body[] = {level[96], &ret};
  IrScalar param = IR_SCALAR_FLAG;
  IrFunc f = {"deepLimit", &param, 1, IR_SCALAR_NAT, 4096, {body, 2}};
  IrProgram p = {&f, 1};
  yes.expr = &sum[33];
  if (!reject(&p)) return 1;
  yes.expr = &sum[32];
  body[0] = level[97];
  if (!reject(&p)) return 1;
  body[0] = level[96];
  f.local_count = 4097;
  if (!reject(&p)) return 1;
  f.local_count = 4096;

  Diag d;
  diag_init(&d);
  FILE *c = fopen("build/check/native/deep.c", "wb");
  FILE *wasm = fopen("build/check/native/deep.wasm", "wb");
  int ok = c && wasm && write_c11(&p, NULL, NULL, c, &d) &&
           target_write(&p, TARGET_PART_MAIN, wasm, stderr);
  if (c && fclose(c)) ok = 0;
  if (wasm && fclose(wasm)) ok = 0;
  if (d.set) diag_print(&d, stderr);
  return !ok;
}
