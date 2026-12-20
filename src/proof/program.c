#include "proof/program.h"
#include "proof/sponge.h"
#include "front/front.h"
#include "front/lower.h"
#include <stdlib.h>
#include <string.h>

extern const unsigned char provider_source[];
extern const size_t provider_source_len;

void close_unit(CheckedUnit *u) {
  arena_release(&u->arena);
  free(u->keys);
  memset(u, 0, sizeof *u);
}

static int prepare(CheckedUnit *u, const char *path, Diag *diag) {
  Machine m;
  DeclList list;
  char *text;
  size_t len;
  Arena *a = &u->arena;
  if (!read_source(a, path, &text, &len, diag) ||
      !front_load(a, path, text, len, &list, diag) ||
      !check_program(a, &list, &m, diag) || !lower_program(&m, &u->user)) return 0;
  if (!ir_valid(&u->user))
    return diag_fail(diag, "SAFETY_LOWER", NULL, "invalid scalar program");
  u->keys = calloc(u->user.func_count + 1, sizeof *u->keys);
  if (!u->keys || !definition_keys(&list, &m, &u->user, u->keys))
    return diag_fail(diag, "PROOF_ID", NULL, "cannot encode the checked definitions");
  return !u->draft || provider_program(a, &u->provider, diag);
}

int check_unit(CheckedUnit *u, const char *path, int draft, Diag *diag) {
  memset(u, 0, sizeof *u);
  arena_init(&u->arena, (size_t)1 << 30);
  u->draft = draft != 0;
  if (prepare(u, path, diag)) return 1;
  close_unit(u);
  return 0;
}

/* Canonical preorder on the validated scalar subset. No native
   structure bytes, path names, unused declarations or proof terms. */
static void expression(Sponge *s, const IrExpr *x) {
  absorb_u32(s, x->kind);
  if (x->kind == IR_EXPR_CONST) {
    absorb_u32(s, (uint32_t)x->value);
    absorb_u32(s, (uint32_t)(x->value >> 32));
  } else if (x->kind == IR_EXPR_LOCAL) {
    absorb_u32(s, x->local);
  } else {
    absorb_u32(s, x->op);
    expression(s, x->left);
    expression(s, x->right);
  }
}

static void block(Sponge *s, IrBlock b) {
  absorb_u32(s, (uint32_t)b.count);
  for (size_t j = 0; j < b.count; j++) {
    const IrStmt *stmt = b.items[j];
    absorb_u32(s, stmt->kind);
    expression(s, stmt->expr);
    if (stmt->kind == IR_STMT_SET) absorb_u32(s, stmt->local);
    if (stmt->kind == IR_STMT_IF) {
      block(s, stmt->body);
      block(s, stmt->otherwise);
    }
  }
}

static void function(Sponge *s, const IrFunc *f) {
  absorb_u32(s, (uint32_t)f->param_count);
  for (size_t j = 0; j < f->param_count; j++) absorb_u32(s, f->params[j]);
  absorb_u32(s, f->result);
  absorb_u32(s, f->local_count);
  block(s, f->body);
}

void absorb_machine(Sponge *s, const Program *p) {
  function(s, p->entry);
  if (p->draft) {
    absorb_u32(s, (uint32_t)provider_source_len);
    absorb(s, provider_source, provider_source_len);
    for (unsigned j = RANGE; j < FUNCTIONS; j++) function(s, p->link.fn[j]);
  }
}

int select_program(const CheckedUnit *u, const char *name, Program *p, Diag *diag) {
  Sponge s;
  size_t i = 0;
  memset(p, 0, sizeof *p);
  p->draft = u->draft != 0;
  if (u->draft && !link_run(&u->user, name, &u->provider, &p->link, diag)) return 0;
  while (i < u->user.func_count && strcmp(u->user.funcs[i].name, name)) i++;
  if (i == u->user.func_count)
    return diag_fail(diag, "PROOF_ENTRY", name, "expected an executable entry");
  p->entry = u->user.funcs + i;
  memcpy(p->id, u->keys[i].v1, 32);
  hash_start(&s);
  absorb(&s, "usher.machine.v1", sizeof "usher.machine.v1" - 1);
  absorb_u32(&s, p->draft ? UINT32_C(1) : UINT32_C(0));
  absorb(&s, p->id, 32);
  absorb(&s, u->keys[i].resolved, 48);
  absorb_machine(&s, p);
  hash_finish(&s, p->id + 32);
  return 1;
}
