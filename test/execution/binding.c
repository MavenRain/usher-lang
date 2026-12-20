#include "fixtures.h"
#include "proof/circuit.h"
#include "proof/sponge.h"

#include <string.h>

static int program_key(const char *source, const char *entry, unsigned char id[80]) {
  Diag d;
  CheckedUnit u;
  Program p;
  diag_init(&d);
  if (!check_unit(&u, source, 0, &d)) return 0;
  int ok = select_program(&u, entry, &p, &d);
  if (ok) memcpy(id, p.id, 80);
  close_unit(&u);
  return ok;
}

int test_identity(void) {
  /* v1 query hash net, after importing original.lang in a fresh store. */
  static const unsigned char expected[32] = {
    0x22, 0xaa, 0x64, 0x3c, 0x24, 0xe8, 0xb9, 0x4b,
    0x14, 0xea, 0xe6, 0x62, 0xa9, 0xa3, 0xd0, 0xd6,
    0x7a, 0x59, 0x61, 0xf5, 0xe5, 0xd2, 0x91, 0x95,
    0x5b, 0xaf, 0x01, 0xbc, 0xa0, 0xf8, 0xed, 0x83
  };
  unsigned char a[80], b[80], d[80];
  return program_key("test/execution/original.lang", "net", a) &&
         !memcmp(a, expected, sizeof expected) &&
         program_key("test/execution/renamed.lang", "afterCharge", b) &&
         program_key("test/execution/changed.lang", "net", d) &&
         !memcmp(a, b, sizeof a) && memcmp(a, d, 32) && memcmp(a + 32, d + 32, 48);
}

static int same_matrix(const Circuit *a, const Circuit *b) {
  if (a->variables != b->variables || a->rows != b->rows || a->terms != b->terms ||
      memcmp(a->end, b->end, a->form * sizeof *a->end)) return 0;
  for (uint32_t i = 0; i < a->terms; i++)
    if (a->matrix[i].slot != b->matrix[i].slot ||
        a->matrix[i].factor != b->matrix[i].factor) return 0;
  return 1;
}

static int check_bound(const Program *p, unsigned char bytes[224]) {
  unsigned char statement[176], keys[80];
  Circuit a = {0}, b = {0};
  for (unsigned i = 0; i < sizeof keys; i++) keys[i] = (unsigned char)(i + 1);
  memcpy(statement, p->id, 80);
  seal_record(0, p->id + 32, keys, bytes, statement + 80);
  seal_record(1, p->id + 32, keys + 40, bytes + 216, statement + 128);
  int ok = proof_constraints(&a, p, bytes, keys, statement) && circuit_satisfied(&a) &&
           proof_constraints(&b, p, NULL, NULL, statement) && same_matrix(&a, &b);
  if (ok) printf("committed machine: %u rows, %u wires, %u terms\n",
                 a.rows, a.variables, a.terms);
  circuit_free(&a);
  circuit_free(&b);
  unsigned char *changes[] = {
    keys, keys + 79, statement + 80, statement + 175, bytes + 111, bytes + 216
  };
  for (unsigned i = 0; ok && i < sizeof changes / sizeof changes[0]; i++) {
    *changes[i] ^= 1;
    ok = proof_constraints(&a, p, bytes, keys, statement) && !circuit_satisfied(&a);
    circuit_free(&a);
    *changes[i] ^= 1;
  }
  return ok;
}

int test_binding(void) {
  Diag d;
  CheckedUnit u, u2;
  Program p, p2;
  ExampleRun run;
  example_run(RECEIPT, &run);
  diag_init(&d);
  if (!check_unit(&u, run.file, 1, &d)) return 0;
  int ok = select_program(&u, run.entry, &p, &d) && check_bound(&p, run.data);
  if (ok) {
    ok = check_unit(&u2, run.file, 2, &d) && select_program(&u2, run.entry, &p2, &d) &&
         p2.draft == 1 && !memcmp(p.id, p2.id, sizeof p.id);
    if (ok) {
      Circuit c = {0};
      Recording r;
      ok = machine_constraints(&c, &p2, &r, run.data) && circuit_satisfied(&c);
      circuit_free(&c);
    }
    close_unit(&u2);
  }
  close_unit(&u);
  return ok;
}
