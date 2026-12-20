/* Admission runs after type checking and before any entry is lowered.
   Normalize first. Only the scalar fragment below may survive at run time.
   A general proof or helper can use more structure, but cannot expose a
   new data former or smuggle a kit operation into the fragment. */
#include "front/check.h"

#define MAX_EXPORTS 1024u

typedef struct {
  uint64_t lo;
  uint64_t hi;
} Range;

static int refuse(Machine *m, const char *code, const char *why) {
  return diag_fail(m->diag, code, m->def, "%s", why);
}

/* Check the source before normalization can discard a reference. */
static int vocabulary(Machine *m, const Core *t, unsigned depth) {
  uint32_t i;
  if (t == NULL) return 1;
  if (depth > MAX_NORMAL_DEPTH)
    return refuse(m, "SAFETY_BOUND", "the source term is too deep");
  if ((t->kind == CORE_GLOBAL &&
       (t->index >= m->def_count || m->defs[t->index].origin != ORIGIN_PROGRAM)) ||
      (t->kind == CORE_OP && (t->op == OP_FAMILY || t->op == OP_CTOR ||
       t->op == OP_PROJ || t->op == OP_FOLD_FAMILY)))
    return refuse(m, "REFUSE_FORMER", "the kit domain has no R3 derivation");
  if (!vocabulary(m, t->a, depth + 1) || !vocabulary(m, t->b, depth + 1)) return 0;
  for (i = 0; i < t->argc; i++)
    if (!vocabulary(m, t->args[i], depth + 1)) return 0;
  return 1;
}

static int checked(const Core *t) {
  return t && t->kind == CORE_OP && t->argc == 2 && t->args && (t->op == OP_CHECK_ADD ||
         t->op == OP_CHECK_MUL || t->op == OP_CHECK_DIV || t->op == OP_CHECK_FIN);
}

static int numeric(Op op) {
  return op == OP_NAT_ADD || op == OP_NAT_MUL || op == OP_NAT_SUB ||
         op == OP_NAT_DIV || op == OP_NAT_LE || op == OP_NAT_EQ;
}

static int arithmetic(Machine *m, Op op, Range x, Range y, Range *out) {
  if (op == OP_NAT_ADD) {
    if (x.hi > UINT64_MAX - y.hi)
      return refuse(m, "SAFETY_OVERFLOW", "cannot bound natAdd. Handle checkedAdd instead");
    out->lo = x.lo + y.lo;
    out->hi = x.hi + y.hi;
  } else if (op == OP_NAT_MUL) {
    if (y.hi && x.hi > UINT64_MAX / y.hi)
      return refuse(m, "SAFETY_OVERFLOW", "cannot bound natMul. Handle checkedMul instead");
    out->lo = x.lo * y.lo;
    out->hi = x.hi * y.hi;
  } else if (op == OP_NAT_DIV) {
    if (!y.lo) return refuse(m, "SAFETY_DIVISOR", "cannot prove the divisor positive. Handle checkedDiv instead");
    out->lo = x.lo / y.hi;
    out->hi = x.hi / y.lo;
  } else if (op == OP_NAT_SUB) {
    out->lo = x.lo > y.hi ? x.lo - y.hi : 0;
    out->hi = x.hi > y.lo ? x.hi - y.lo : 0;
  } else {
    out->lo = 0;
    out->hi = 1;
  }
  return 1;
}

static void hull(Range x, Range y, Range *out) {
  out->lo = x.lo < y.lo ? x.lo : y.lo;
  out->hi = x.hi > y.hi ? x.hi : y.hi;
}

/* An entry has only option handlers as inner binders. A Fin bound
   belongs to just one success arm. A raw Nat has the full word range. */
typedef struct {
  unsigned left, live;
  uint64_t size[MAX_NORMAL_DEPTH + 1];
  int index[MAX_NORMAL_DEPTH + 1];
} Bounds;

static int bounds(Machine *m, const Core *t, unsigned depth, Bounds *entry, Range *out) {
  Range x, y, ignore;
  uint32_t i;
  const Core *const *a;
  if (!t || (t->argc && !t->args))
    return refuse(m, "SAFETY_LOWER", "missing scalar expression");
  if (entry && !entry->left)
    return refuse(m, "SAFETY_BOUND", "the scalar expression is too large");
  if (entry) entry->left--;
  if (depth > MAX_NORMAL_DEPTH)
    return refuse(m, "SAFETY_BOUND", "the normal form is too deep");
  out->lo = 0;
  out->hi = UINT64_MAX;
  if (t->kind == CORE_NAT) {
    out->lo = out->hi = t->nat;
    return 1;
  }
  if (t->kind == CORE_TRAP)
    return refuse(m, "SAFETY_OVERFLOW", "a trap cannot occur in a checked term");
  if (t->kind == CORE_VAR) return 1;
  if (t->kind == CORE_OP) {
    a = t->args;
    if (!t->argc && (t->op == OP_FLAG_YES || t->op == OP_FLAG_NO)) {
      out->lo = out->hi = t->op == OP_FLAG_YES;
      return 1;
    }
    if (entry && t->op == OP_INDEX && t->argc == 1 && a[0] && a[0]->kind == CORE_VAR &&
        a[0]->index < entry->live) {
      unsigned slot = entry->live - 1u - a[0]->index;
      if (!entry->index[slot]) return refuse(m, "SAFETY_LOWER", "expected a checked index");
      if (entry->size[slot]) out->hi = entry->size[slot] - 1;
      return 1;
    }
    if (numeric(t->op) && t->argc == 2)
      return bounds(m, a[0], depth + 1, entry, &x) &&
             bounds(m, a[1], depth + 1, entry, &y) && arithmetic(m, t->op, x, y, out);
    if (t->op == OP_FLAG_IF && t->argc == 3) {
      if (!bounds(m, a[0], depth + 1, entry, &ignore) ||
          !bounds(m, a[1], depth + 1, entry, &x) ||
          !bounds(m, a[2], depth + 1, entry, &y)) return 0;
      hull(x, y, out);
      return 1;
    }
    if (t->op == OP_OPTION_ELIM && t->argc == 3 && checked(a[2]) &&
        a[1] && a[1]->kind == CORE_LAM) {
      Range first;
      if (!bounds(m, a[2]->args[0], depth + 2, entry, &first) ||
          !bounds(m, a[2]->args[1], depth + 2, entry, &ignore) ||
          !bounds(m, a[0], depth + 1, entry, &x)) return 0;
      if (entry) {
        entry->size[entry->live] = first.hi;
        entry->index[entry->live++] = a[2]->op == OP_CHECK_FIN;
      }
      if (!bounds(m, a[1]->b, depth + 2, entry, &y)) return 0;
      if (entry) entry->live--;
      hull(x, y, out);
      return 1;
    }
    if (t->op == OP_FOLD_NAT || t->op == OP_UNFOLD ||
        (entry && (t->op == OP_FOLD_LIST || t->op == OP_FOLD_FAMILY)))
      return refuse(m, "SAFETY_BOUND", "the iteration or allocation bound is unknown");
  }
  if (entry)
    return refuse(m, "SAFETY_LOWER", "no bounded scalar lowering for this expression");
  if (t->a && !bounds(m, t->a, depth + 1, 0, &ignore)) return 0;
  if (t->b && !bounds(m, t->b, depth + 1, 0, &ignore)) return 0;
  for (i = 0; i < t->argc; i++)
    if (!bounds(m, t->args[i], depth + 1, 0, &ignore)) return 0;
  return 1;
}

int scalar_bounds(Machine *m, const Core *term) {
  Range range;
  Bounds budget = {0};
  budget.left = MAX_NORMAL_NODES;
  return bounds(m, term, 0, &budget, &range);
}

static const Core *normal(Machine *m, uint32_t level, const Value *v, int entry) {
  const Core *term;
  Range range;
  m->quote_left = MAX_NORMAL_NODES;
  m->bounding_quote = 1;
  term = quote_value(m, level, v);
  m->bounding_quote = 0;
  if (term == NULL || !(entry ? scalar_bounds(m, term) : bounds(m, term, 0, 0, &range)))
    return NULL;
  return term;
}

/* True when TYPE produces or packages a type family (... -> Type n) in a
   positive position. Function domains (such as a transport motive P) are
   contravariant and remain allowed. */
int has_type_family(Machine *m, const Value *type, uint32_t level, unsigned depth) {
  unsigned arity = 0;
  if (!type || depth > MAX_NORMAL_DEPTH) return 0;
  while (type && type->kind == VAL_PI) {
    if (depth + arity >= MAX_NORMAL_DEPTH) return 0;
    type = closure_apply(m, type, val_var(m, level + arity));
    arity++;
  }
  if (!type) return 0;
  if (arity && type->kind == VAL_UNIV) return 1;
  if (type->kind == VAL_SIGMA)
    return has_type_family(m, type->dom, level + arity, depth + arity + 1) ||
           has_type_family(m, closure_apply(m, type, val_var(m, level + arity)),
                           level + arity + 1, depth + arity + 1);
  if (type->kind == VAL_OP) {
    if ((type->op == OP_PROD || type->op == OP_SUM) && type->argc >= 2)
      return has_type_family(m, type->args[0], level + arity, depth + arity + 1) ||
             has_type_family(m, type->args[1], level + arity, depth + arity + 1);
    if ((type->op == OP_OPTION || type->op == OP_LIST || type->op == OP_EQ) && type->argc >= 1)
      return has_type_family(m, type->args[0], level + arity, depth + arity + 1);
  }
  return 0;
}

static int allowed_type(Machine *m, const Value *type) {
  const Value *orig = type;
  uint32_t level = 0;
  int scalar = 1;
  while (type && type->kind == VAL_PI) {
    if (!val_is(type->dom, OP_NAT) && !val_is(type->dom, OP_FLAG)) scalar = 0;
    if (level >= MAX_NORMAL_DEPTH)
      return refuse(m, "SAFETY_BOUND", "too many type binders");
    type = closure_apply(m, type, val_var(m, level));
    level++;
  }
  if (type == NULL) return 0;
  if (scalar && level > ENTRY_PARAMS_MAX && (val_is(type, OP_NAT) || val_is(type, OP_FLAG)))
    return refuse(m, "SAFETY_BOUND", "an entry has more than 16 parameters");
  if (has_type_family(m, orig, 0, 0))
    return refuse(m, "REFUSE_FORMER", "type families require an R3 derivation");
  return 1;
}

int admit_one(Machine *m, uint32_t i, unsigned *exports) {
  Entry sig;
  if (i >= m->def_count) return refuse(m, "INTERNAL", "invalid admission index");
  DefInfo *def = &m->defs[i];
  if (def->origin != ORIGIN_PROGRAM) return 1;
  m->def = def->name;
  m->fuel = EVAL_FUEL_STEPS;
  if (!vocabulary(m, def->declared, 0) || !vocabulary(m, def->body, 0) ||
      !allowed_type(m, def->type)) return 0;
  def->normal_type = normal(m, 0, def->type, 0);
  if (!def->normal_type) return 0;
  int entry = entry_of(m, def->type, &sig);
  if (m->diag->set) return 0;
  if (entry && ++*exports > MAX_EXPORTS)
    return refuse(m, "SAFETY_BOUND", "too many entry points");
  /* A direct forwarding definition has no computation of its own. Its
     type was checked against the earlier definition. Share the earlier
     admission and lower the same residual under the new export name. */
  if (m->body_use && def->body->kind == CORE_GLOBAL && def->body->index < i) {
    const DefInfo *prior = &m->defs[def->body->index];
    if (prior->normal_type && prior->value && entry == (prior->entry != NULL)) {
      def->entry = prior->entry;
      def->residual = prior->residual;
      def->value = prior->value;
      return 1;
    }
  }
  const Value *v = def_value(m, i);
  if (entry) {
    for (uint32_t k = 0; k < sig.param_count && v; k++)
      v = apply_value(m, v, val_var(m, k));
  }
  if (!v) return 0;
  const Core *term = normal(m, entry ? sig.param_count : 0, v, entry);
  if (!term || m->diag->set) return 0;
  if (entry) {
    Entry *saved = arena_alloc(m->arena, sizeof *saved);
    if (!saved) return refuse(m, "OOM", "no room for the entry signature");
    *saved = sig;
    def->entry = saved;
    def->residual = term;
  }
  return 1;
}

int admit_counted(Machine *m, uint32_t *admitted) {
  unsigned exports = 0;
  *admitted = 0;
  for (; *admitted < m->def_count; (*admitted)++)
    if (!admit_one(m, *admitted, &exports)) return 0;
  m->def = NULL;
  return 1;
}

int admit_program(Machine *m) {
  uint32_t admitted;
  return admit_counted(m, &admitted);
}
