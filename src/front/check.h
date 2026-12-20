/* The type checker, the refusals R1-R4 and the eval command. SHARED by the
   tcc kits. */
#ifndef LANG_FRONT_CHECK_H
#define LANG_FRONT_CHECK_H

#include "front/core.h"

#define ENTRY_PARAMS_MAX 16u
#define MAX_NORMAL_NODES 4096u
#define MAX_NORMAL_DEPTH 128u
#define UNIVERSE_MAX 2u

/* An entry: a program definition of type Nat, Flag, or a function of Nat and
   Flag arguments to a Nat or Flag result. */
typedef struct Entry {
  uint32_t param_count;
  int param_flag[ENTRY_PARAMS_MAX];
  int result_flag;
} Entry;

/* Checks the domain declarations, then the program, into M. Returns 1, or 0
   after a diagnostic. */
int check_program(Arena *arena, const DeclList *decls, Machine *m, Diag *diag);
/* TYPED includes the domain. ADMITTED counts definitions accepted by admission. */
int check_counted(Arena *arena, const DeclList *decls, Machine *m, Diag *diag,
                  size_t *typed, uint32_t *admitted);
/* A transaction schedules the same checks one declaration at a time. */
int check_start(Arena *arena, const DeclList *decls, Machine *m, Diag *diag);
int check_one(Machine *m, const DeclList *decls, size_t index);
int admit_one(Machine *m, uint32_t index, unsigned *exports);
int check_new_name(Machine *m, const char *name);
/* Returns 1 when TYPE is the type of an entry. */
int entry_of(Machine *m, const Value *type, Entry *out);
/* Check the user vocabulary and prove the bounds on each entry. */
int admit_program(Machine *m);
int admit_counted(Machine *m, uint32_t *admitted);
int has_type_family(Machine *m, const Value *type, uint32_t level, unsigned depth);
int scalar_bounds(Machine *m, const Core *term);
int core_builtin(const char *name);
int core_reserved(const char *name);
/* Evaluates the definition NAME on ARGS and prints the result. Returns 0, 1
   after a diagnostic, or 2 after an EVAL_ARGS diagnostic. */
int eval_command(Machine *m, const char *name, char *const *args, int arg_count, FILE *out, FILE *err);

#endif
