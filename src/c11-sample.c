/* Build-time controls. Compute expected words from checked source.
   The C and Wasm runners only transport values. The full gate adds
   the scalar grid and the independent S9 transition oracle. */
#include <inttypes.h>
#include <string.h>
#include "c11.h"

extern const unsigned char host_source[];
extern const size_t host_source_len;

/* eval_command can fill a cache in the definition table. Keep that
   cache in the same disposable arena as the temporary values. */
static int evaluate(const Machine *src, const char *entry, char **args, int count, FILE *answers) {
  Machine m = *src;
  Arena scratch;
  arena_init(&scratch, (size_t)32 << 20);
  m.arena = &scratch;
  size_t bytes = m.def_count * sizeof *m.defs;
  m.defs = arena_alloc(&scratch, bytes);
  int ok = m.defs != NULL;
  if (ok) {
    memcpy(m.defs, src->defs, bytes);
    ok = !eval_command(&m, entry, args, count, answers, stderr);
  }
  arena_release(&scratch);
  return ok;
}

static int scalars(const Machine *m, const IrProgram *user, FILE *host, FILE *input, FILE *answers) {
  fputs("#include <stdint.h>\n#include <stdio.h>\n", host);
  for (unsigned i = 0; i < user->func_count; i++) {
    const IrFunc *f = user->funcs + i;
    fprintf(host, "extern uint64_t usher_f%u(", i);
    if (!f->param_count) fputs("void", host);
    for (unsigned j = 0; j < f->param_count; j++) fputs(j ? ", uint64_t" : "uint64_t", host);
    fputs(");\n", host);
  }
  fputs("int main(void) {\n", host);
  for (unsigned i = 0; i < user->func_count; i++) {
    const IrFunc *f = user->funcs + i;
    for (int high = 0; high <= (f->param_count != 0); high++) {
      char *args[ENTRY_PARAMS_MAX];
      fprintf(host, "  printf(\"%%llu\\n\", (unsigned long long)usher_f%u(", i);
      fputs(f->name, input);
      for (unsigned j = 0; j < f->param_count; j++) {
        args[j] = !high ? "0" : f->params[j] == IR_SCALAR_FLAG ? "1" : "18446744073709551615";
        fprintf(host, "%s%sULL", j ? ", " : "", args[j]);
        fprintf(input, " %s", args[j]);
      }
      fputs("));\n", host);
      fputc('\n', input);
      if (!evaluate(m, f->name, args, (int)f->param_count, answers)) return 0;
    }
  }
  fputs("  return ferror(stdout) || fflush(stdout);\n}\n", host);
  return 1;
}

static void word(FILE *out, uint64_t n) {
  for (unsigned i = 0; i < 8; i++, n /= 256) fprintf(out, "%02x", (unsigned)(n % 256));
}

static int draft(const Machine *m, const char *entry, FILE *host, FILE *input, FILE *answers) {
  /* A single printable byte overlaps the header. Both pins agree
     with a live sole recipient at epoch two. Acknowledge the write. */
  char *args[] = {"197121", "5", "1", "1"};
  const uint64_t first = UINT64_C(432347767629873665);
  const uint64_t last = UINT64_C(2738190776843567617);
  FILE *policy = tmpfile();
  if (!policy) return 0;
  int ok = evaluate(m, entry, args, 4, policy) && !fseek(policy, 0, SEEK_SET);
  int v = ok ? fgetc(policy) : EOF;
  ok = (v == '0' || v == '1') && fgetc(policy) == '\n' && fgetc(policy) == EOF && !ferror(policy);
  if (fclose(policy) || !ok) return 0;
  if (fwrite(host_source, 1, host_source_len, host) != host_source_len) return 0;
  fprintf(input, "197121 5 1 0 1 %" PRIu64 " %" PRIu64 " 7e%062u\n", first, last, 0u);
  int pass = v == '1';
  fprintf(answers, "%d 6 0 ", pass ? 8 : 2);
  word(answers, pass ? 8 : 2);
  const uint64_t accepted[] = {1, first, 16, 32, last, 1, 1, 1, 197121, 1};
  for (unsigned i = 0; i < sizeof accepted / sizeof accepted[0]; i++)
    word(answers, pass ? accepted[i] : 0);
  fprintf(answers, "%02x%062u", pass ? 126u : 0u, 0u);
  if (pass) fprintf(answers, " c:6 e:%" PRIu64 ":6", first);
  fputc('\n', answers);
  return 1;
}

int c11_sample(const Machine *m, const IrProgram *user, const char *entry,
               FILE *host, FILE *input, FILE *answers) {
  return (entry ? draft(m, entry, host, input, answers) : scalars(m, user, host, input, answers)) &&
         !ferror(host) && !ferror(input) && !ferror(answers);
}
