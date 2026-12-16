#ifndef USHER_STORE_INTERNAL_H
#define USHER_STORE_INTERNAL_H

#include "store/store.h"
#include "front/check.h"
#include "front/front.h"
#include "front/lower.h"
#include "cube/kernel.h"
#include <sqlite3.h>
#include <string.h>

#define STORE_SLOTS 2048u
#define STORE_DEPTH 256u
#define STORE_FRAME (4u << 20)
#define STORE_DISPLAY (1u << 20)
#define STORE_REFS 131072u
#define STORE_LABEL 256

typedef struct {
  unsigned char *data;
  uint32_t size;
} Bytes;

typedef struct {
  char hash[65];
  Bytes syntax, signature, core;
  const char *display;
} Object;

typedef enum { VALUE, TEST, CONTRACT, PROOF } Role;

typedef struct Slot Slot;
typedef struct Ref Ref;
struct Ref {
  Slot *target;
  int transparent;
  Ref *next;
};

typedef struct {
  Ref *head, *tail;
} Routes;

struct Slot {
  sqlite3_int64 id;
  const char *name;
  Object old, version;
  Routes prior, refs;
  Ref *core_start;
  Decl decl;
  Role role;
  unsigned supplied;  /* One-based source order, zero for stored declarations. */
  unsigned order;     /* One-based position in the dependency order. */
  uint32_t index;     /* Executable definition number, or UINT32_MAX for a proof. */
  int affected, needed, changed, force, role_set, reused;
  Slot *used_by;
};

typedef struct {
  sqlite3 *db;
  Arena *arena;
  Diag *diag;
  const char *space;
  const char *subject;
  Slot *slot;
  unsigned count, routes;
  sqlite3_int64 last;
  int historical;
  char *display_buf;
  char summary[256];
} Store;

int fault(Store *s, const char *code, const char *message);
void *reserve(Store *s, size_t n);
Slot *by_name(Store *s, const char *name);
Slot *by_hash(Store *s, const char *id);
int route(Store *s, Routes *r, Slot *target, int used);
int is_digest(const char *text);
void object_hash(const Object *v, char hex[65]);
void detail_hash(const Diag *diag, char hex[65]);
int same_bytes(Bytes left, Bytes right);
int core_mentions(const Core *t, unsigned index);
int resolve_deps(Store *s, Slot *slot);
int same_source(Store *s, Slot *slot);
int decode_syntax(Store *s, Slot *slot);
int restore_core(Store *s, Slot *slot, Machine *m);
int encode_checked(Store *s, Slot *slot, Machine *m);

int sql_fail(Store *s);
int execute(Store *s, const char *sql);
int statement(Store *s, sqlite3_stmt **q, const char *sql);
int finish(Store *s, sqlite3_stmt *q, int rc);
int bind_text(sqlite3_stmt *q, int i, const char *v);
int read_object(Store *s, sqlite3_stmt *q, int col, Object *object);
int fetch(Store *s, Object *object);
int load_names(Store *s);
int persist(Store *s, Slot *slot);
int record_detail(Store *s, char id[65]);
int namespace_name(Store *s, const char *name);
int update(Store *s, int argc, char **argv);
int stored_eval(Store *s, int argc, char **argv);
int valid_query_form(const char *form);
int query(Store *s, const char *form, const char *key);
int rename_slot(Store *s, const char *from, const char *to);
int snapshot(Store *s, const char *dest);
int resolve_id(Store *s, const char *key, char id[65]);

#endif
