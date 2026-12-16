/* Exercise the boundary a second time with deliberately bad residuals.
   None of these failures may publish a partially compiled program. */
#include "front/check.h"
#include "front/lower.h"
#include <string.h>

static int check(const char *name, const Core *t, int flag, const char *error) {
  Arena a;
  Diag diag;
  Machine m = {0};
  IrProgram ir = {0};
  Entry entry = {0};
  DefInfo defs[2] = {0};
  Core zero = {0};
  Entry first = {0};
  arena_init(&a, (size_t)1 << 20);
  diag_init(&diag);
  m.arena = &a;
  m.diag = &diag;
  m.defs = defs;
  m.def_count = 2;
  zero.kind = CORE_NAT;
  defs[0].name = "firstEntry";
  defs[0].origin = ORIGIN_PROGRAM;
  defs[0].residual = &zero;
  defs[0].entry = &first;
  defs[1].name = name;
  defs[1].origin = ORIGIN_PROGRAM;
  defs[1].residual = t;
  defs[1].entry = &entry;
  entry.result_flag = flag;
  int accepted = lower_program(&m, &ir);
  int ok = error ? !accepted && !ir.func_count && diag.code && !strcmp(diag.code, error)
                 : accepted && ir.func_count == 2 && ir_valid(&ir) && !diag.set;
  if (!ok) fprintf(stderr, "FAIL %s expected %s, got %s with %zu entries\n", name,
                   error ? error : "ok", diag.code ? diag.code : "ok", ir.func_count);
  arena_release(&a);
  return ok;
}

int main(void) {
  Core a = {0}, b = {0}, op = {0}, bad = {0};
  const Core *args[] = {&a, &b};
  a.kind = b.kind = CORE_NAT;
  a.nat = UINT64_MAX;
  b.nat = 1;
  op.kind = CORE_OP;
  op.op = OP_NAT_ADD;
  op.args = args;
  op.argc = 2;
  bad.kind = CORE_TRAP;
  int ok = check("trapped", &bad, 0, "SAFETY_OVERFLOW");
  ok &= check("overflow", &op, 0, "SAFETY_OVERFLOW");
  op.op = OP_NAT_MUL;
  ok &= check("exact", &op, 0, NULL);
  ok &= check("wrongResult", &op, 1, "SAFETY_LOWER");
  op.op = OP_NAT_EQ;
  ok &= check("flag", &op, 1, NULL);
  ok &= check("wrongFlag", &op, 0, "SAFETY_LOWER");
  bad.kind = CORE_VAR;
  ok &= check("free", &bad, 0, "SAFETY_LOWER");
  {
    Core add = {0}, yes = {0}, idx = {0};
    const Core *yes_args[] = {&add, &b};
    add.kind = CORE_OP;
    add.op = OP_NAT_ADD;
    add.args = args;
    add.argc = 2;
    yes.kind = CORE_OP;
    yes.op = OP_FLAG_YES;
    yes.args = yes_args;
    yes.argc = 2;
    ok &= check("flagYesArgs", &yes, 0, "SAFETY_LOWER");
    idx.kind = CORE_OP;
    idx.op = OP_INDEX;
    yes_args[0] = &idx;
    ok &= check("flagYesNullIndex", &yes, 0, "SAFETY_LOWER");
  }
  if (ok) puts("lowering: 9 checks passed");
  return !ok;
}
