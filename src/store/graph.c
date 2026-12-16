/* The old graph determines obligations. The proposed graph determines
   check order. Keeping both matters when a replacement drops a use. */
#include "store/internal.h"

typedef struct {
  Store *s;
  Machine m;
  DeclList decls;
  size_t domain;
  Slot **order;
  unsigned n, exports;
  unsigned checked, rechecked, rehashed, reused, tests, contracts, proofs;
} Plan;

Slot *by_name(Store *s, const char *name) {
  for (unsigned i = 0; i < s->count; i++)
    if (!strcmp(s->slot[i].name, name)) return &s->slot[i];
  return NULL;
}

static Slot *new_slot(Store *s, const char *name) {
  if (s->count >= STORE_SLOTS || s->last == INT64_MAX) {
    fault(s, "STORE_LIMIT", "too many definitions");
    return NULL;
  }
  Slot *p = &s->slot[s->count++];
  p->name = name;
  p->id = ++s->last;
  p->index = UINT32_MAX;
  return p;
}

/* Historical reads build a fresh namespace containing only immutable
   targets. It may contain several old versions of the same definition. */
Slot *by_hash(Store *s, const char *id) {
  for (unsigned i = 0; i < s->count; i++)
    if (!strcmp(s->slot[i].old.hash, id)) return &s->slot[i];
  char *name = reserve(s, 68);
  if (!name) return NULL;
  snprintf(name, 68, "%%h%s", id);
  Slot *p = new_slot(s, name);
  if (p) {
    memcpy(p->old.hash, id, 65);
    memcpy(p->version.hash, id, 65);
  }
  return p;
}

static int collect(Store *s, DeclList *list, size_t domain, int argc, char **argv) {
  if (list->count == domain) return fault(s, "STORE_INPUT", "no definitions supplied");
  DeclList dom_decls = {list->items, domain, domain};
  Machine dom;
  if (!check_start(s->arena, &dom_decls, &dom, s->diag)) return 0;
  for (size_t i = 0; i < domain; i++)
    if (!check_one(&dom, &dom_decls, i)) return 0;
  for (size_t i = domain; i < list->count; i++) {
    Decl *d = &list->items[i];
    s->subject = d->name;
    if (d->kind == DECL_AXIOM) return fault(s, "REFUSE_AXIOM", "an axiom has no proof");
    if (d->kind == DECL_FAMILY) return fault(s, "REFUSE_DATA", "a program cannot declare a family");
    if (d->is_rec) return fault(s, "REFUSE_REC", "recursive definitions are refused");
    if (!namespace_name(s, d->name) || !check_new_name(&dom, d->name)) return 0;
    Slot *p = by_name(s, d->name);
    if (!p) p = new_slot(s, d->name);
    if (!p) return 0;
    if (p->supplied) return fault(s, "REFUSE_NAME", "duplicate definition");
    p->decl = *d;
    p->supplied = (unsigned)(i - domain) + 1;
    p->affected = 1;
  }
  for (int i = 1; i < argc; i += 2) {
    s->subject = argv[i + 1];
    Slot *p = by_name(s, s->subject);
    if (!p || !p->supplied) return fault(s, "STORE_ROLE", "supply the obligation in this transaction");
    Role role = !strcmp(argv[i], "--test") ? TEST : !strcmp(argv[i], "--contract") ? CONTRACT : VALUE;
    if (role == VALUE || p->role_set || (p->role != VALUE && p->role != role))
      return fault(s, "STORE_ROLE", "invalid or conflicting obligation");
    p->role = role;
    p->role_set = 1;
  }
  for (unsigned i = 0; i < s->count; i++) {
    Slot *p = &s->slot[i];
    s->subject = p->name;
    if (!p->supplied) p->refs = p->prior;
    else if (!resolve_deps(s, p)) return 0;
  }
  return 1;
}

static int affected(Store *s, int force) {
  int more = 1;
  while (more) {
    more = 0;
    for (unsigned i = 0; i < s->count; i++) {
      Slot *p = &s->slot[i];
      if (force ? p->force : p->affected) continue;
      for (Ref *r = p->prior.head; r; r = r->next) {
        if (force ? !r->target->force : !r->target->affected) continue;
        if (force && !p->supplied)
          return diag_fail(s->diag, "STORE_INCOMPLETE", p->name,
                           "include this dependent of %s in the type change", r->target->name);
        if (force) p->force = 1;
        else p->affected = 1;
        more = 1;
        break;
      }
    }
  }
  return 1;
}

static int schedule(Plan *p) {
  Store *s = p->s;
  p->order = reserve(s, s->count * sizeof *p->order);
  if (!p->order || !affected(s, 0)) return 0;
  for (unsigned i = 0; i < s->count; i++) s->slot[i].needed = s->slot[i].affected;
  int more = 1;
  while (more) {
    more = 0;
    for (unsigned i = 0; i < s->count; i++) {
      Slot *item = &s->slot[i];
      if (!item->needed) continue;
      for (Ref *r = item->refs.head; r; r = r->next) {
        if (!r->target->needed) more = r->target->needed = 1;
      }
    }
  }
  for (;;) {
    unsigned before = p->n;
    Slot *blocked = NULL;
    for (unsigned i = 0; i < s->count; i++) {
      Slot *item = &s->slot[i];
      if (item->order || !item->needed) continue;
      Ref *r = item->refs.head;
      while (r && r->target->order) r = r->next;
      if (r) blocked = item;
      else {
        p->order[p->n++] = item;
        item->order = p->n;
      }
    }
    if (!blocked) return 1;
    if (p->n == before)
      return diag_fail(s->diag, "REFUSE_REC", blocked->name, "cycle in the proposed definitions");
  }
}

static int prepare(Plan *plan, const DeclList *source) {
  Store *s = plan->s;
  DeclList *list = &plan->decls;
  list->cap = list->count = plan->domain + plan->n;
  list->items = reserve(s, list->count * sizeof *list->items);
  if (!list->items) return 0;
  memcpy(list->items, source->items, plan->domain * sizeof *list->items);
  for (unsigned i = 0; i < plan->n; i++) {
    Slot *item = plan->order[i];
    s->subject = item->name;
    if (!s->historical && item->old.hash[0]) {
      if (!fetch(s, &item->old)) return 0;
      if (!item->supplied && !decode_syntax(s, item)) return 0;
    }
    list->items[plan->domain + i] = item->decl;
  }
  if (!check_start(s->arena, list, &plan->m, s->diag)) return 0;
  for (size_t i = 0; i < plan->domain; i++)
    if (!check_one(&plan->m, list, i)) return 0;
  return 1;
}

typedef struct {
  Store *s;
  Slot *checking;
} Observer;

static void used(void *context, const char *name) {
  Observer *o = context;
  Slot *target = by_name(o->s, name);
  if (target && target != o->checking) target->used_by = o->checking;
}

static int equality(const Core *t) {
  while (t && t->kind == CORE_PI) t = t->b;
  return t && t->kind == CORE_OP && t->op == OP_EQ;
}

static int obligation(Plan *plan, Slot *slot) {
  Store *s = plan->s;
  const DefInfo *def = slot->index == UINT32_MAX ? NULL : &plan->m.defs[slot->index];
  if (!def || equality(def->normal_type)) {
    if (slot->role == TEST || slot->role == CONTRACT)
      return fault(s, "STORE_ROLE", "expected an executable Flag obligation");
    slot->role = PROOF;
    plan->proofs++;
    return 1;
  }
  if (slot->role == PROOF) return fault(s, "STORE_ROLE", "cannot discard a proof obligation");
  if (slot->role == VALUE) return 1;
  if (!def->entry || def->entry->param_count || !def->entry->result_flag)
    return fault(s, "STORE_ROLE", "an obligation must have type Flag");
  /* Running an obligation is separate from conversion and R1. */
  plan->m.body_use = NULL;
  const Value *v = def_value(&plan->m, slot->index);
  plan->m.body_use = used;
  if (!v) return 0;
  if (slot->role == TEST) plan->tests++;
  else plan->contracts++;
  return val_is(v, OP_FLAG_YES) || fault(s, slot->role == TEST ? "STORE_TEST" : "STORE_CONTRACT",
                                        "expected flagYes, got flagNo");
}

static int check_slot(Plan *p, Slot *item, unsigned position, Observer *observer) {
  Store *s = p->s;
  Machine *m = &p->m;
  int dependent = 0, transparent = 0;
  s->subject = m->def = item->name;
  m->fuel = EVAL_FUEL_STEPS;
  observer->checking = item;
  for (Ref *r = item->prior.head; r; r = r->next) {
    if (!r->target->changed) continue;
    dependent = 1;
    if (r->transparent) transparent = 1;
  }
  int work = item->supplied || dependent;
  int kernel = cube_marker(item->decl.type);
  int retype = kernel || item->force || transparent || (dependent && item->role == PROOF) ||
               (item->supplied && (!dependent || !same_source(s, item)));
  if (s->diag->set) return 0;
  if (retype) {
    if (!check_one(m, &p->decls, p->domain + position)) return 0;
    if (!kernel) item->index = m->def_count - 1;
    if (work) {
      if (dependent) p->rechecked++;
      else p->checked++;
    }
  } else {
    /* Retain conversion observations on the unchanged inputs. */
    for (Ref *r = item->prior.head; r; r = r->next)
      if (r->transparent) r->target->used_by = item;
    if (!restore_core(s, item, m)) return 0;
    if (dependent) {
      item->reused = 1;
      p->reused++;
    }
  }
  if (!kernel && !admit_one(m, item->index, &p->exports)) return 0;
  if (!work) return 1;
  if (!obligation(p, item) || !encode_checked(s, item, m)) return 0;
  item->changed = strcmp(item->old.hash, item->version.hash) != 0;
  if (dependent) p->rehashed++;
  if (item->old.hash[0] && !same_bytes(item->old.signature, item->version.signature)) {
    item->force = 1;
    if (!affected(s, 1)) return 0;
  }
  return persist(s, item);
}

/* Edits can reverse an old edge. A caller can then be ready before
   the old ancestor whose type changes. Validate any such provisional
   reuse in the caller's own prefix before publishing the new graph. */
static int finish_changes(Plan *p, Observer *observer) {
  Store *s = p->s;
  DefInfo *prefix = NULL;
  for (unsigned i = 0; i < p->n; i++) {
    Slot *item = p->order[i];
    if (!item->force || !item->reused) continue;
    Machine m = p->m;
    s->subject = item->name;
    if (!prefix) prefix = reserve(s, m.def_cap * sizeof *prefix);
    if (!prefix) return 0;
    m.defs = prefix;
    m.def_count = item->index;
    m.fuel = EVAL_FUEL_STEPS;
    memcpy(prefix, p->m.defs, m.def_count * sizeof *prefix);
    memset(&prefix[m.def_count], 0, sizeof *prefix);
    observer->checking = item;
    unsigned entries = 0;
    Object saved = item->version;
    if (!check_one(&m, &p->decls, p->domain + i) ||
        !admit_one(&m, item->index, &entries) || !encode_checked(s, item, &m)) return 0;
    if (!same_bytes(saved.syntax, item->version.syntax) ||
        !same_bytes(saved.signature, item->version.signature) ||
        !same_bytes(saved.core, item->version.core))
      return fault(s, "STORE_CONFLICT", "rechecked definition differs from the provisional result");
    if (!persist(s, item)) return 0;
    p->reused--;
    p->rechecked++;
  }
  return 1;
}

static int lower(Plan *p) {
  IrProgram program;
  if (!lower_program(&p->m, &program)) return 0;
  Arena *arena = p->s->arena;
  return arena->limit_bytes - arena->used_bytes >= ((size_t)16 << 20) ||
         fault(p->s, "SAFETY_BOUND", "insufficient evaluation space");
}

static int begin_plan(Store *s, Plan *p, DeclList *source, const char *file) {
  char *text = NULL;
  size_t len = 0;
  s->slot = reserve(s, STORE_SLOTS * sizeof *s->slot);
  if (!s->slot || (file && !read_source(s->arena, file, &text, &len, s->diag))) return 0;
  if (!front_load(s->arena, file ? "input" : "store", file ? text : "", len, source, s->diag)) return 0;
  p->s = s;
  while (p->domain < source->count && source->items[p->domain].origin == ORIGIN_DOMAIN)
    p->domain++;
  return 1;
}

int update(Store *s, int argc, char **argv) {
  Plan plan = {0};
  DeclList source;
  if (!begin_plan(s, &plan, &source, argv[0]) || !load_names(s) ||
      !collect(s, &source, plan.domain, argc, argv) || !schedule(&plan) ||
      !prepare(&plan, &source)) return 0;
  Observer observer = {s, NULL};
  plan.m.body_use = used;
  plan.m.context = &observer;
  for (unsigned i = 0; i < plan.n; i++)
    if (!check_slot(&plan, plan.order[i], i, &observer)) return 0;
  if (!finish_changes(&plan, &observer)) return 0;
  plan.m.body_use = NULL;
  if (!lower(&plan)) return 0;
  snprintf(s->summary, sizeof s->summary,
           "checked=%u rechecked=%u rehashed=%u reused=%u tests=%u contracts=%u proofs=%u",
           plan.checked, plan.rechecked, plan.rehashed, plan.reused, plan.tests, plan.contracts, plan.proofs);
  return 1;
}

static int stored_eval_inner(Store *s, int argc, char **argv, Slot **out_root) {
  Plan plan = {0};
  DeclList source;
  char id[65];
  s->historical = 1;
  if (!resolve_id(s, argv[0], id) || !begin_plan(s, &plan, &source, NULL)) return 0;
  Slot *root = by_hash(s, id);
  *out_root = root;
  if (!root) return 0;
  for (unsigned i = 0; i < s->count; i++) {
    Slot *p = &s->slot[i];
    s->subject = p->name;
    if (!fetch(s, &p->old) || !decode_syntax(s, p) || !resolve_deps(s, p)) return 0;
    p->affected = 1;
  }
  if (!schedule(&plan) || !prepare(&plan, &source)) return 0;
  for (unsigned i = 0; i < plan.n; i++) {
    Slot *p = plan.order[i];
    s->subject = p->name;
    if (!check_one(&plan.m, &plan.decls, plan.domain + i)) return 0;
    if (!cube_marker(p->decl.type)) {
      p->index = plan.m.def_count - 1;
      if (!admit_one(&plan.m, p->index, &plan.exports)) return 0;
    }
    if (!encode_checked(s, p, &plan.m) || strcmp(p->old.hash, p->version.hash) ||
        !same_bytes(p->old.syntax, p->version.syntax) || !same_bytes(p->old.signature, p->version.signature) ||
        !same_bytes(p->old.core, p->version.core))
      return fault(s, "STORE_CORRUPT", "replayed content differs from the stored definition");
  }
  if (!lower(&plan)) return 0;
  s->subject = argv[0];
  if (root->index == UINT32_MAX) return fault(s, "REFUSE_ERASURE", "a proof has no executable value");
  return eval_command(&plan.m, root->name, argv + 1, argc - 1, stdout, stderr) == 0;
}

/* Reconstruct an immutable closure from hashes, with no dependence on
   live names or slot routes. Recheck before running the public evaluator. */
int stored_eval(Store *s, int argc, char **argv) {
  Slot *root = NULL;
  int ok = stored_eval_inner(s, argc, argv, &root);
  if (!ok && s->diag->set) {
    if (root && !strcmp(s->diag->def, root->name))
      snprintf(s->diag->def, sizeof s->diag->def, "%s", argv[0]);
    else if (s->diag->def[0] == '%' && s->diag->def[1] == 'h')
      memmove(s->diag->def, s->diag->def + 2, strlen(s->diag->def + 2) + 1);
  }
  return ok;
}
