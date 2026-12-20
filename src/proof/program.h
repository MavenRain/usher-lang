#ifndef USHER_PROOF_PROGRAM_H
#define USHER_PROOF_PROGRAM_H

#include "front/check.h"
#include "proof/sponge.h"
#include "run-link.h"

typedef struct {
  unsigned char v1[32], resolved[48];
} DefinitionKey;

typedef struct {
  Arena arena;
  IrProgram user, provider;
  DefinitionKey *keys;
  int draft;
} CheckedUnit;

/* Function pointers borrow the unit. All verifier inputs here are public. */
typedef struct {
  int draft;
  const IrFunc *entry;
  RunLink link;
  unsigned char id[80];
} Program;

int definition_keys(const DeclList *list, const Machine *m, const IrProgram *ir,
                    DefinitionKey *keys);
int check_unit(CheckedUnit *u, const char *path, int draft, Diag *diag);
int select_program(const CheckedUnit *u, const char *name, Program *program, Diag *diag);
void close_unit(CheckedUnit *u);
void absorb_machine(Sponge *s, const Program *p);

#endif
