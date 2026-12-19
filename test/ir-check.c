/* Exercise the writer boundary independently of source admission. */
#include "target.h"
#include "c11.h"
#include <string.h>

static int check(IrProgram *prog, const char *what, int expected) {
  char message[128] = {0};
  FILE *out = tmpfile(), *err = tmpfile();
  int ok = 0;
  if (out && err) {
    int accepted = target_write(prog, TARGET_PART_MAIN, out, err);
    long bytes = ftell(out);
    rewind(err);
    if (!fgets(message, sizeof message, err)) message[0] = 0;
    ok = accepted == expected &&
         (expected ? bytes > 8 && !message[0]
                   : bytes == 0 && strstr(message, "SAFETY_LOWER") != NULL);
    if (!ok)
      fprintf(stderr, "FAIL %s expected %d, got %d, bytes %ld, diagnostic %s\n",
              what, expected, accepted, bytes, message);
  }
  if (out && fclose(out)) ok = 0;
  if (err && fclose(err)) ok = 0;
  Diag d;
  diag_init(&d);
  out = tmpfile();
  if (!out) return 0;
  int accepted = write_c11(prog, NULL, NULL, out, &d);
  long bytes = ftell(out);
  if (fclose(out) || accepted != expected ||
      (expected ? bytes <= 0 || d.set : bytes != 0 || !d.set || strcmp(d.code, "SAFETY_LOWER"))) {
    fprintf(stderr, "FAIL C11 %s expected %d, got %d, bytes %ld\n", what, expected, accepted, bytes);
    ok = 0;
  }
  return ok;
}

int main(void) {
  IrExpr zero = {0}, read = {0}, load = {0};
  IrStmt bad = {0}, ret = {0}, branch = {0}, set = {0};
  const IrStmt *items[] = {&bad, &ret}, *arm[] = {&set};
  IrFunc func = {0};
  IrProgram p = {&func, 1};
  int ok;
  zero.kind = IR_EXPR_CONST;
  read.kind = IR_EXPR_LOCAL;
  load.kind = IR_EXPR_LOAD;
  load.left = &zero;
  ret.kind = IR_STMT_RETURN;
  ret.expr = &zero;
  bad.kind = IR_STMT_TRAP;
  func.name = "entry";
  func.body.items = items;
  func.body.count = 2;
  func.local_count = 1;
  ok = check(&p, "trap", 0);
  bad.kind = IR_STMT_ALLOC;
  ok &= check(&p, "allocation", 0);
  bad.kind = IR_STMT_REPEAT;
  bad.expr = &zero;
  ok &= check(&p, "unverified loop", 0);
  set.kind = IR_STMT_SET;
  set.expr = &zero;
  items[0] = &set;
  ret.expr = &load;
  ok &= check(&p, "load", 0);
  ret.expr = &read;
  ok &= check(&p, "bounded scalar", 1);
  read.local = 1;
  ok &= check(&p, "out of range", 0);
  read.local = 0;
  branch.kind = IR_STMT_IF;
  branch.expr = &zero;
  branch.body.items = arm;
  branch.body.count = 1;
  items[0] = &branch;
  ok &= check(&p, "only one arm assigns", 0);
  branch.otherwise = branch.body;
  ok &= check(&p, "both arms assign", 1);
  func.body.count = 1;
  ok &= check(&p, "no return", 0);
  func.body.count = 2;
  func.name = "foo\nbar";
  ok &= check(&p, "newline in name", 0);
  func.name = "foo bar";
  ok &= check(&p, "space in name", 0);
  if (ok) puts("IR safety: 11 checks passed");
  return !ok;
}
