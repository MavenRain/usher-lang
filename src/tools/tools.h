/* Shared program checks and local tool commands. */
#ifndef USHER_TOOLS_H
#define USHER_TOOLS_H

#include "front/front.h"
#include "front/lower.h"

#define ARENA_LIMIT_BYTES ((size_t)1 << 30)
#define REPORT_BYTES 8192u

typedef struct {
  size_t parsed;
  size_t typed;
  size_t laws;
} Progress;

/* Keep the compiler's exact phase order even when progress is requested. */
int prepare_program(Arena *arena, const char *path, const char *text, size_t len,
                    Machine *m, IrProgram *prog, Progress *counts, Diag *diag);
int evaluation_room(const Arena *arena, Diag *diag);

/* Lengths count bytes. No terminator is required. Stop at the first error. */
typedef struct {
  char *data;
  size_t cap;
  size_t len;
  int failed;
} Output;

void emit_bytes(Output *out, const char *s, size_t n);
void emit_text(Output *out, const char *s);
void emit_json(Output *out, const char *s, size_t n);
int flush_output(const Output *out);
size_t utf8_width(const char *s, size_t n);

int check_text(Arena *arena, const char *name, const char *src, size_t len,
               Progress *counts, Diag *diag);
void check_report(Output *out, int status, const Progress *counts, const Diag *diag);
int json_command(const char *path);
int format_source(Arena *arena, const char *name, const char *src, size_t len,
                  Output *out, Diag *diag);
int format_command(int argc, char **argv);
int mcp_command(void);

#endif
