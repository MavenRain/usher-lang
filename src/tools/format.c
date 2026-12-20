/* Print parsed source, including well-formed declarations that check rejects.
   All output stays private until the new spelling parses to the same tree. */
#include "tools/tools.h"

#include <inttypes.h>
#include <string.h>

#define MARGIN 92u
#define MAX_INDENT 16u

typedef struct {
  size_t space, end, indent;
} Break;

typedef struct {
  Arena *arena;
  Diag *diag;
  Output flat;
  Break *breaks;
  size_t count, cap;
  size_t steps;
} Printer;

static int same_name(const char *a, const char *b) {
  return a == b || (a && b && !strcmp(a, b));
}

/* Ignore coordinates only. An application spine and a grouped binder
   can each have many more nodes than the parser's nesting bound. Walk
   them in a loop. Compare a shared group annotation just once. */
static int same_term(Printer *p, const Term *a, const Term *b) {
  const Term *lhs = NULL, *rhs = NULL;
  while (a != b) {
    if (!a || !b || a->kind != b->kind || a->nat != b->nat ||
        !same_name(a->name, b->name)) return 0;
    if (!p->steps)
      return diag_fail(p->diag, "FMT_LIMIT", NULL, "too many annotation comparisons");
    p->steps--;
    if (a->kind == TERM_APP) {
      if (!same_term(p, a->right, b->right)) return 0;
      a = a->left;
      b = b->left;
    } else {
      if ((lhs != a->left || rhs != b->left) && !same_term(p, a->left, b->left)) return 0;
      lhs = a->left;
      rhs = b->left;
      a = a->right;
      b = b->right;
    }
  }
  return 1;
}

static int same_fields(Printer *p, const Field *a, const Field *b, size_t count) {
  for (size_t i = 0; i < count; i++) {
    if (!same_name(a[i].name, b[i].name)) return 0;
    if (i && a[i].type == a[i-1].type && b[i].type == b[i-1].type) continue;
    if (!same_term(p, a[i].type, b[i].type)) return 0;
  }
  return 1;
}

static int same_decl(Printer *p, const Decl *a, const Decl *b) {
  if (a->kind != b->kind || a->is_rec != b->is_rec || !same_name(a->name, b->name) ||
      a->param_count != b->param_count || a->ctor_count != b->ctor_count ||
      !same_term(p, a->type, b->type) || !same_term(p, a->body, b->body) ||
      !same_fields(p, a->params, b->params, a->param_count)) return 0;
  for (size_t i = 0; i < a->ctor_count; i++) {
    const Ctor *x = &a->ctors[i], *y = &b->ctors[i];
    if (!same_name(x->name, y->name) || x->field_count != y->field_count ||
        !same_fields(p, x->fields, y->fields, x->field_count)) return 0;
  }
  return 1;
}

/* A break belongs to the following argument, binder or body. Try the
   group flat. If it runs over the margin, indent and try its children. */
static Break *space(Printer *p, size_t indent) {
  if (p->count == p->cap) {
    p->flat.failed = 1;
    return NULL;
  }
  Break *b = &p->breaks[p->count++];
  b->space = p->flat.len;
  b->indent = indent < MAX_INDENT ? indent : MAX_INDENT;
  emit_text(&p->flat, " ");
  return b;
}

static void finish(Printer *p, Break *b) {
  if (b) b->end = p->flat.len;
}

static void layout(Printer *p, Output *out) {
  static const char spaces[MAX_INDENT + 1] = "                ";
  size_t start = 0, indent = 0;
  for (size_t i = 0; i < p->count && !out->failed; i++) {
    const Break *b = &p->breaks[i];
    if (indent + b->end - start <= MARGIN) continue;
    emit_bytes(out, p->flat.data + start, b->space - start);
    emit_text(out, "\n");
    indent = b->indent;
    emit_bytes(out, spaces, indent);
    start = b->space + 1;
  }
  emit_bytes(out, p->flat.data + start, p->flat.len - start);
  emit_text(out, "\n");
  p->flat.len = p->count = 0;
}

typedef enum { BODY, DOMAIN, ATOM } Position;
static void term(Printer *p, const Term *t, Position pos, size_t indent);

static void application(Printer *p, const Term *t, size_t indent) {
  const Term *fn = t;
  size_t n = 0;
  while (fn->kind == TERM_APP) {
    n++;
    fn = fn->left;
  }
  const Term **args = arena_alloc(p->arena, n * sizeof *args);
  if (!args) {
    diag_fail(p->diag, "OOM", NULL, "no room for application arguments");
    return;
  }
  for (size_t i = n; i > 0; i--) {
    args[i-1] = t->right;
    t = t->left;
  }
  term(p, fn, ATOM, indent);
  for (size_t i = 0; i < n && !p->flat.failed && !p->diag->set; i++) {
    Break *b = space(p, indent + 2);
    term(p, args[i], ATOM, indent + 2);
    finish(p, b);
  }
}

static void annotation(Printer *p, const Term *type, size_t indent) {
  emit_text(&p->flat, " : ");
  term(p, type, BODY, indent);
  emit_text(&p->flat, ")");
}

/* Group adjacent equal written types. Parsing expands the group back
   to the same sequence of binders, each with its original scope. */
static const Term *group(Printer *p, const Term *t, size_t indent) {
  const Term *type = t->left;
  TermKind kind = t->kind;
  if (type) emit_text(&p->flat, "(");
  for (;;) {
    emit_text(&p->flat, t->name);
    const Term *next = t->right;
    if (p->flat.failed || p->diag->set ||
        next->kind != kind || !next->name || !same_term(p, t->left, next->left)) {
      if (type) annotation(p, type, indent);
      return next;
    }
    emit_text(&p->flat, " ");
    t = next;
  }
}

static void term(Printer *p, const Term *t, Position pos, size_t indent) {
  if (p->flat.failed || p->diag->set) return;
  int paren = (pos == ATOM && t->kind == TERM_APP) ||
              (pos != BODY && (t->kind == TERM_PI || t->kind == TERM_SIGMA || t->kind == TERM_LAM));
  if (paren) emit_text(&p->flat, "(");
  switch (t->kind) {
    case TERM_VAR:
      emit_text(&p->flat, t->name);
      break;
    case TERM_UNIV:
    case TERM_NAT: {
      char n[32];
      if (t->kind == TERM_UNIV) emit_text(&p->flat, "Type ");
      int used = snprintf(n, sizeof n, "%" PRIu64, t->nat);
      if (used <= 0 || (size_t)used >= sizeof n) p->flat.failed = 1;
      else emit_bytes(&p->flat, n, (size_t)used);
      break;
    }
    case TERM_APP:
      application(p, t, indent);
      break;
    case TERM_LAM: {
      emit_text(&p->flat, "fun");
      do {
        Break *b = space(p, indent + 2);
        t = group(p, t, indent + 2);
        finish(p, b);
      } while (t->kind == TERM_LAM && !p->flat.failed && !p->diag->set);
      emit_text(&p->flat, " =>");
      Break *body = space(p, indent + 2);
      term(p, t, BODY, indent + 2);
      finish(p, body);
      break;
    }
    case TERM_PI:
    case TERM_SIGMA: {
      Break *b = NULL;
      do {
        TermKind kind = t->kind;
        if (t->name) t = group(p, t, indent);
        else {
          term(p, t->left, DOMAIN, indent);
          t = t->right;
        }
        emit_text(&p->flat, kind == TERM_PI ? " ->" : " *");
        finish(p, b);
        b = space(p, indent + 2);
      } while ((t->kind == TERM_PI || t->kind == TERM_SIGMA) && !p->flat.failed && !p->diag->set);
      term(p, t, BODY, indent + 2);
      finish(p, b);
      break;
    }
  }
  if (paren) emit_text(&p->flat, ")");
}

static void fields(Printer *p, const Field *f, size_t n) {
  size_t i = 0;
  while (i < n && !p->flat.failed && !p->diag->set) {
    Break *b = space(p, 2);
    emit_text(&p->flat, "(");
    emit_text(&p->flat, f[i].name);
    i++;
    while (i < n && !p->flat.failed && !p->diag->set && same_term(p, f[i-1].type, f[i].type)) {
      emit_text(&p->flat, " ");
      emit_text(&p->flat, f[i++].name);
    }
    annotation(p, f[i-1].type, 2);
    finish(p, b);
  }
}

static void declaration(Printer *p, const Decl *d) {
  if (d->kind == DECL_FAMILY) {
    emit_text(&p->flat, "family ");
    emit_text(&p->flat, d->name);
    fields(p, d->params, d->param_count);
    emit_text(&p->flat, " :=");
    for (size_t i = 0; i < d->ctor_count && !p->flat.failed && !p->diag->set; i++) {
      const Ctor *c = &d->ctors[i];
      Break *b = space(p, 2);
      if (i) emit_text(&p->flat, "| ");
      emit_text(&p->flat, c->name);
      fields(p, c->fields, c->field_count);
      finish(p, b);
    }
    return;
  }
  emit_text(&p->flat, d->kind == DECL_AXIOM ? "axiom " : d->is_rec ? "def rec " : "def ");
  emit_text(&p->flat, d->name);
  if (d->type) {
    emit_text(&p->flat, " : ");
    term(p, d->type, BODY, 0);
  }
  if (d->body) {
    emit_text(&p->flat, " :=");
    Break *b = space(p, 2);
    term(p, d->body, BODY, 2);
    finish(p, b);
  }
}

/* The lexer has already accepted this range. Only a comment can
   contain two consecutive hyphens. Preserve even non-text bytes. */
static void comments(Output *out, const char *s, const char *end, int trailing) {
  while (end - s >= 2 && !out->failed) {
    if (s[0] != '-' || s[1] != '-') {
      s++;
      continue;
    }
    if (trailing && out->len) emit_text(out, "\n");
    trailing = 0;
    const char *start = s;
    while (s < end && *s != '\n') s++;
    const char *tail = s;
    while (tail > start && (tail[-1] == ' ' || tail[-1] == '\t' || tail[-1] == '\r')) tail--;
    emit_bytes(out, start, (size_t)(tail - start));
    emit_text(out, "\n");
  }
}

static int starts_decl(TokKind kind) {
  return kind == TOK_KW_DEF || kind == TOK_KW_AXIOM || kind == TOK_KW_FAMILY;
}

static int parse(Arena *a, const char *name, const char *src, size_t n,
                 TokenList *tokens, DeclList *decls, Diag *diag) {
  return lex_source(a, name, src, n, tokens, diag) &&
         parse_source(a, name, ORIGIN_PROGRAM, tokens, decls, diag);
}

static int print_source(Printer *p, const char *src, size_t len, const TokenList *tokens,
                        const DeclList *decls, Output *out) {
  const char *start = src;
  const Token *tok = tokens->items;
  for (size_t i = 0; i < decls->count; i++) {
    if (i) emit_text(out, "\n");
    /* Include a comment on the final token's line. The following
       lines introduce the next declaration or form a final note. */
    tok++;
    while (tok->kind != TOK_EOF && !starts_decl(tok->kind)) tok++;
    const char *end = tok[-1].text + tok[-1].len;
    while (end < tok->text && *end != '\n') end++;
    comments(out, start, end, 0);
    if (out->failed) break;
    start = end;
    declaration(p, &decls->items[i]);
    if (p->flat.failed || out->failed || p->diag->set) break;
    layout(p, out);
    if (out->failed) break;
  }
  if (!out->failed && !p->flat.failed && !p->diag->set)
    comments(out, start, src + len, 1);
  if (out->failed || p->flat.failed)
    return diag_fail(p->diag, "FMT_SIZE", NULL, "formatted source exceeds %zu bytes", SOURCE_MAX_BYTES);
  return !p->diag->set;
}

int format_source(Arena *arena, const char *name, const char *src, size_t len,
                  Output *out, Diag *diag) {
  TokenList tokens;
  DeclList before = {0}, after = {0};
  Printer p = {0};
  if (!parse(arena, name, src, len, &tokens, &before, diag)) return 1;
  p.arena = arena;
  p.diag = diag;
  p.steps = 64 * SOURCE_MAX_BYTES;
  p.flat.cap = SOURCE_MAX_BYTES;
  p.flat.data = arena_alloc(arena, p.flat.cap);
  p.cap = tokens.count;
  p.breaks = arena_alloc(arena, p.cap * sizeof *p.breaks);
  if (!p.flat.data || !p.breaks)
    return diag_fail(diag, "OOM", NULL, "no room for layout") + 1;
  if (!print_source(&p, src, len, &tokens, &before, out)) return 1;
  if (!parse(arena, name, out->data, out->len, &tokens, &after, diag)) return 1;
  if (before.count != after.count)
    return diag_fail(diag, "FMT_TREE", NULL, "declaration count changed") + 1;
  for (size_t i = 0; i < before.count; i++)
    if (!same_decl(&p, &before.items[i], &after.items[i]))
      return diag_fail(diag, "FMT_TREE", before.items[i].name, "syntax tree changed") + 1;
  return 0;
}

int format_command(int argc, char **argv) {
  int compare = argc > 0 && !strcmp(argv[0], "--check");
  if (argc != 1 + compare) {
    fputs("usage: langc fmt [--check] FILE\n", stderr);
    return 2;
  }
  const char *path = argv[compare];
  Diag diag;
  Arena arena;
  char *src;
  size_t len;
  int status = 2;
  diag_init(&diag);
  arena_init(&arena, ARENA_LIMIT_BYTES);
  Output out = {arena_alloc(&arena, SOURCE_MAX_BYTES), SOURCE_MAX_BYTES, 0, 0};
  if (!out.data) diag_fail(&diag, "OOM", NULL, "no room for output");
  else if (read_source(&arena, path, &src, &len, &diag)) {
    status = format_source(&arena, path, src, len, &out, &diag);
    if (!status && compare && (len != out.len || memcmp(src, out.data, len)))
      status = diag_fail(&diag, "FMT_DIFFERENT", NULL, "run langc fmt %s", path) + 1;
    if (!status && !compare && !flush_output(&out)) {
      diag_fail(&diag, "IO", NULL, "cannot write formatted source");
      status = 2;
    }
  }
  if (diag.set) diag_print(&diag, stderr);
  arena_release(&arena);
  return status;
}
