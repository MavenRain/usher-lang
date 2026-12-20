#include "tools/tools.h"
#include "cube/kernel.h"
#include "front/check.h"

#include <string.h>

/* Count written claims. A helper can use a path or return a pair of
   paths without declaring an equality as its own result. No reduction
   or second proof attempt spends the checker's remaining budget. */
static int written_law(const Decl *d) {
  const Term *t = d->type;
  if (d->kind != DECL_DEF || !t) return 0;
  int proof = cube_marker(t);
  if (proof) t = t->right;
  while (t->kind == TERM_PI) t = t->right;
  for (unsigned i = 0; i < 3; i++) {
    if (t->kind != TERM_APP) return 0;
    t = t->left;
  }
  if (t->kind != TERM_VAR) return 0;
  if (!proof) return !strcmp(t->name, "Eq");
  return !strcmp(t->name, "Path") || !strcmp(t->name, "PathP");
}

int prepare_program(Arena *arena, const char *path, const char *text, size_t len,
                    Machine *m, IrProgram *prog, Progress *counts, Diag *diag) {
  DeclList decls;
  size_t typed = 0;
  uint32_t admitted = 0;
  int accepted = front_load(arena, path, text, len, &decls, diag) &&
                 check_counted(arena, &decls, m, diag, &typed, &admitted);
  if (counts) {
    *counts = (Progress){0};
    uint32_t slot = 0;
    for (size_t i = 0; i < decls.count; i++) {
      const Decl *d = &decls.items[i];
      int is_proof = d->origin == ORIGIN_PROGRAM && d->kind == DECL_DEF && cube_marker(d->type);
      uint32_t def_slot = slot;
      if (i < typed && d->kind == DECL_DEF && !is_proof) slot++;
      if (d->origin != ORIGIN_PROGRAM) continue;
      counts->parsed++;
      if (i < typed) {
        counts->typed++;
        if (written_law(d) && (is_proof || typed < decls.count || def_slot < admitted))
          counts->laws++;
      }
    }
  }
  return accepted && lower_program(m, prog);
}

int evaluation_room(const Arena *arena, Diag *diag) {
  if (arena->limit_bytes - arena->used_bytes < ((size_t)16 << 20))
    return diag_fail(diag, "SAFETY_BOUND", NULL, "insufficient evaluation space");
  return 1;
}

int check_text(Arena *arena, const char *name, const char *src, size_t len,
               Progress *counts, Diag *diag) {
  Machine m;
  IrProgram prog;
  return prepare_program(arena, name, src, len, &m, &prog, counts, diag) &&
         evaluation_room(arena, diag) ? 0 : 1;
}

static const char *hint(const char *code) {
  static const struct {
    const char *code;
    const char *action;
  } fixes[] = {
    {"NAME_UNKNOWN", "Check the spelling and define the name before this use."},
    {"REFUSE_REC", "Place dependencies first. Use fold for structural recursion."},
    {"REFUSE_AXIOM", "Replace the axiom with a definition and a checked proof."},
    {"REFUSE_DATA", "Use an existing former such as Prod, Sum or List."},
    {"REFUSE_FORMER", "Build the type from admitted formers such as Prod, Sum and List."},
    {"REFUSE_PARTIAL", "Supply every case and the value to inspect."},
    {"REFUSE_ERASURE", "Pass a run-time value to the entry. Keep proof arguments in the proof."},
    {"REFUSE_NAME", "Choose a fresh name that does not shadow a primitive."},
    {"TYPE_ARITY", "Match the arguments to the declared parameters in order."},
    {"TYPE_INFER", "Give the definition a result type and annotate the ambiguous binders."},
    {"TYPE_NOT_FUNCTION", "Check the head of the application and remove extra arguments."},
    {"TYPE_UNIVERSE", "Check the levels of both the type and its inferred sort."},
    {"TYPE_REFL", "Compare the normalized sides. Fix the computation or supply a proof."},
    {"CUBE_TYPE", "Check binder types and the expected result. For a path check both endpoints."},
    {"CUBE_AFFINE", "Use each affine argument at most once per branch. Use split to unpack a pair."},
    {"CUBE_CAPTURE", "Pass the affine value explicitly or use a Once function."},
    {"CUBE_ARITY", "Supply every argument of the primitive in one application."},
    {"CUBE_LEVEL", "Give the universe level explicitly as 0, 1 or 2."},
    {"CUBE_NAME", "Check the proof name and place its definition before this use."},
    {"CUBE_VARIANCE", "Use only the first coordinate of each dimension in a path or path face."},
    {"CUBE_LEFT", "Substitute zero in the line and compare with the left endpoint."},
    {"CUBE_RIGHT", "Substitute one in the line and compare with the right endpoint."},
    {"CUBE_OVERLAP", "Restrict both tubes to their common face and make their lines agree."},
    {"CUBE_BASE", "Check each tube at zero against the base on its face."},
    {"CUBE_SYSTEM", "Give each tube a face, line and remaining system. End with closed."},
    {"CUBE_GLUE", "Map each partial point to the base and check equality on its face."},
    {"CUBE_DIM", "Build the dimension with the generated pair operations in docs/KERNEL.md."},
    {"CUBE_FACE", "Compare normalized face formulas. Leave unassigned dimensions open."},
    {"CUBE_PAIR", "Compare both coordinates of the dimension expressions."},
    {"CUBE_FIN", "Use an index below the bound and give a fold arm for each possible code."},
    {"SAFETY_OVERFLOW", "Use checked arithmetic and handle both some and none."},
    {"SAFETY_INDEX", "Prove the index strictly below its bound or use checkedFin."},
    {"SAFETY_DIVISOR", "Prove a positive divisor or handle the result of checkedDiv."},
    {"SAFETY_LOWER", "Keep the entry scalar. Eliminate helper data before returning."},
    {"LEX_NAT_RANGE", "Use a Nat from 0 through 18446744073709551615."},
    {"LEX_CHAR", "Check the indicated byte and separate adjacent tokens with spaces."},
    {"PARSE_EXPECT", "Check the indicated token, paired parentheses and the := before a body."},
    {"PARSE_DEPTH", "Reduce nesting. Move inner terms into earlier named definitions."},
    {"IO", "Check the file path and read permissions."},
    {"IO_SIZE", "Reduce the input to at most 1048576 bytes."},
    {"USAGE", "Run langc check --json FILE with exactly one file."},
    {"OOM", "Reduce the input or factor out repeated subterms."},
    {"CHECK_DEPTH", "Move nested expressions into earlier named definitions."},
    {"EVAL_DEPTH", "Reduce the nesting of calls and folds needed to check the term."},
    {"EVAL_FUEL", "Reduce repeated computation during normalization. Check the sizes of static folds."},
    {"SAFETY_BOUND", "Give explicit bounds and reduce the size of the residual entry."},
    {"CUBE_LIMIT", "Split the proof into smaller named lemmas."}
  };
  for (size_t i = 0; i < sizeof fixes / sizeof fixes[0]; i++)
    if (!strcmp(code, fixes[i].code)) return fixes[i].action;
  if (!strncmp(code, "CUBE_", 5))
    return "Isolate the failing proof. Check its type and boundaries against docs/KERNEL.md.";
  if (!strncmp(code, "TYPE_", 5))
    return "Annotate the subterm and compare its type with the expected domain.";
  return "Isolate the first failing declaration and check it with its earlier dependencies.";
}

static void field(Output *out, const char *s) {
  emit_json(out, s, strlen(s));
}

void check_report(Output *out, int status, const Progress *counts, const Diag *diag) {
  char buf[192];
  int n = snprintf(buf, sizeof buf,
      "{\"ok\":%s,\"counts\":{\"parsed\":%zu,\"typed\":%zu,\"laws_discharged\":%zu},\"diagnostic\":",
      status ? "false" : "true", counts->parsed, counts->typed, counts->laws);
  if (n < 0 || (size_t)n >= sizeof buf) {
    out->failed = 1;
    return;
  }
  emit_bytes(out, buf, (size_t)n);
  if (status == 0) {
    emit_text(out, "null}");
    return;
  }
  const char *code = diag->set ? diag->code : "INTERNAL";
  emit_text(out, "{\"code\":");
  field(out, code);
  emit_text(out, ",\"definition\":");
  if (!diag->set || !strcmp(diag->def, "-")) emit_text(out, "null");
  else field(out, diag->def);
  emit_text(out, ",\"message\":");
  field(out, diag->set ? diag->msg : "check failed without a diagnostic");
  emit_text(out, ",\"hint\":");
  field(out, hint(code));
  emit_text(out, "}}");
}

int json_command(const char *path) {
  char buf[REPORT_BYTES], *src;
  Output out = {buf, sizeof buf, 0, 0};
  Progress counts = {0};
  size_t len;
  Arena arena;
  Diag diag;
  int status = 2;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  diag_init(&diag);
  if (!path) diag_fail(&diag, "USAGE", NULL, "expected one program path");
  else if (read_source(&arena, path, &src, &len, &diag))
    status = check_text(&arena, path, src, len, &counts, &diag);
  check_report(&out, status, &counts, &diag);
  arena_release(&arena);
  emit_text(&out, "\n");
  return flush_output(&out) ? status : 2;
}
