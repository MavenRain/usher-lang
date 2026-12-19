#ifndef USHER_C11_H
#define USHER_C11_H

#include "front/check.h"
#include "ir.h"

/* Validate the entire scalar input or both units of a draft.
   The writer has no path to the final destination. */
int write_c11(const IrProgram *user, const char *entry, const IrProgram *provider,
              FILE *out, Diag *diag);
int c11_sample(const Machine *m, const IrProgram *user, const char *entry,
               FILE *host, FILE *input, FILE *answers);
int build_c11(Machine *m, const IrProgram *user, const char *entry, const char *path);

#endif
