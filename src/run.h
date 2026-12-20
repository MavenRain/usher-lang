#ifndef USHER_RUN_H
#define USHER_RUN_H

#include "front/base.h"
#include "ir.h"

typedef enum { RUN_WASM, RUN_COMPONENT } RunFormat;

int provider_program(Arena *arena, IrProgram *provider, Diag *diag);
int validate_module(FILE *module, Diag *diag);
/* Takes ownership of the validated stream on every path. */
int publish_component(FILE *module, const char *path, Diag *diag);
int build_run(Arena *arena, const IrProgram *user, const char *entry,
              const char *path, RunFormat format, Diag *diag);
int write_run(const IrProgram *user, const char *entry, const IrProgram *provider,
              FILE *module, Diag *diag);

#endif
