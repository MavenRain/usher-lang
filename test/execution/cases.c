#include "fixtures.h"
#include "proof/circuit.h"

#include <string.h>

static int check(const ExampleRun *run, const unsigned char *bytes) {
  CheckedUnit u;
  Diag d;
  Program p;
  Circuit c = {0};
  Recording r;
  diag_init(&d);
  if (!check_unit(&u, run->file, (int)run->draft, &d) ||
      !select_program(&u, run->entry, &p, &d)) {
    diag_print(&d, stderr);
    close_unit(&u);
    return -1;
  }
  int made = machine_constraints(&c, &p, &r, bytes);
  int ok = made ? circuit_satisfied(&c) : -1;
  if (ok == 1 && bytes == run->data) {
    printf("%s: %u constraints, %u variables, %u terms\n",
           run->name, c.rows, c.variables, c.terms);
  }
  circuit_free(&c);
  close_unit(&u);
  return ok;
}

int test_machine(void) {
  return test_records(check);
}
