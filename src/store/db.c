#include "store/internal.h"

int fault(Store *s, const char *code, const char *message) {
  return diag_fail(s->diag, code, s->subject, "%s", message);
}

void *reserve(Store *s, size_t n) {
  void *p = arena_alloc(s->arena, n);
  if (!p) fault(s, "OOM", "no space in the compiler arena");
  return p;
}

int sql_fail(Store *s) {
  return fault(s, "STORE_SQL", s->db ? sqlite3_errmsg(s->db) : "cannot open the store");
}

int execute(Store *s, const char *sql) {
  return sqlite3_exec(s->db, sql, NULL, NULL, NULL) == SQLITE_OK || sql_fail(s);
}

int statement(Store *s, sqlite3_stmt **q, const char *sql) {
  return sqlite3_prepare_v2(s->db, sql, -1, q, NULL) == SQLITE_OK || sql_fail(s);
}

int finish(Store *s, sqlite3_stmt *q, int rc) {
  if (rc != SQLITE_DONE) sql_fail(s);
  if (sqlite3_finalize(q) != SQLITE_OK) sql_fail(s);
  return !s->diag->set;
}

int bind_text(sqlite3_stmt *q, int i, const char *v) {
  return sqlite3_bind_text(q, i, v, -1, SQLITE_TRANSIENT) == SQLITE_OK;
}

static int bind_bytes(sqlite3_stmt *q, int i, Bytes b) {
  const void *p = b.size ? (const void *)b.data : (const void *)"";
  return sqlite3_bind_blob(q, i, p, (int)b.size, SQLITE_TRANSIENT) == SQLITE_OK;
}

static int read_blob(Store *s, sqlite3_stmt *q, int col, Bytes *out) {
  if (sqlite3_column_type(q, col) != SQLITE_BLOB)
    return fault(s, "STORE_CORRUPT", "invalid object field");
  int n = sqlite3_column_bytes(q, col);
  const void *p = sqlite3_column_blob(q, col);
  if (n < 0 || n > (int)STORE_FRAME || (n && !p))
    return fault(s, "STORE_CORRUPT", "invalid object field");
  out->size = (uint32_t)n;
  out->data = reserve(s, (size_t)n + 1);
  if (!out->data) return 0;
  if (n) memcpy(out->data, p, (size_t)n);
  return 1;
}

static const char *read_string(Store *s, sqlite3_stmt *q, int col, int cap) {
  if (sqlite3_column_type(q, col) != SQLITE_TEXT) {
    fault(s, "STORE_CORRUPT", "invalid stored text");
    return NULL;
  }
  const char *p = (const char *)sqlite3_column_text(q, col);
  int len = sqlite3_column_bytes(q, col);
  if (!p || len < 1 || len >= cap || memchr(p, 0, (size_t)len)) {
    fault(s, "STORE_CORRUPT", "invalid stored text");
    return NULL;
  }
  char *str = arena_strndup(s->arena, p, (size_t)len);
  if (!str) fault(s, "OOM", "no room for stored text");
  return str;
}

int read_object(Store *s, sqlite3_stmt *q, int col, Object *v) {
  char expected[65];
  if (!read_blob(s, q, col, &v->syntax) || !read_blob(s, q, col + 1, &v->signature) ||
      !read_blob(s, q, col + 2, &v->core)) return 0;
  v->display = read_string(s, q, col + 3, STORE_DISPLAY);
  if (!v->display) return 0;
  object_hash(v, expected);
  if (strcmp(v->hash, expected))
    return fault(s, "STORE_CORRUPT", "object digest does not match its content");
  return 1;
}

int fetch(Store *s, Object *v) {
  sqlite3_stmt *q;
  if (!statement(s, &q, "SELECT syntax,signature,core,display FROM objects WHERE hash=?1")) return 0;
  int rc = bind_text(q, 1, v->hash) ? sqlite3_step(q) : SQLITE_ERROR;
  if (rc == SQLITE_DONE) fault(s, "STORE_NOT_FOUND", "unknown definition hash");
  if (rc == SQLITE_ROW) {
    read_object(s, q, 0, v);
    rc = sqlite3_step(q);
  }
  return finish(s, q, rc);
}

static int object_row(Store *s, const Object *v) {
  sqlite3_stmt *q;
  if (!statement(s, &q, "INSERT INTO objects(hash,syntax,signature,core,display) "
       "VALUES(?1,?2,?3,?4,?5) ON CONFLICT(hash) DO NOTHING")) return 0;
  int bound = bind_text(q, 1, v->hash) && bind_bytes(q, 2, v->syntax) &&
              bind_bytes(q, 3, v->signature) && bind_bytes(q, 4, v->core) && bind_text(q, 5, v->display);
  if (!finish(s, q, bound ? sqlite3_step(q) : SQLITE_ERROR)) return 0;
  if (sqlite3_changes(s->db) == 1) return 1;
  if (!statement(s, &q, "SELECT 1 FROM objects WHERE hash=?1 AND syntax=?2 AND signature=?3 AND core=?4")) return 0;
  bound = bind_text(q, 1, v->hash) && bind_bytes(q, 2, v->syntax) &&
          bind_bytes(q, 3, v->signature) && bind_bytes(q, 4, v->core);
  int rc = bound ? sqlite3_step(q) : SQLITE_ERROR;
  if (rc == SQLITE_DONE) fault(s, "STORE_CONFLICT", "different content already stored at this hash");
  if (rc == SQLITE_ROW) rc = sqlite3_step(q);
  return finish(s, q, rc);
}

static Slot *slot_id(Store *s, sqlite3_int64 id) {
  unsigned lo = 0, hi = s->count;
  while (lo < hi) {
    unsigned mid = lo + (hi - lo) / 2;
    if (s->slot[mid].id == id) return &s->slot[mid];
    if (s->slot[mid].id < id) lo = mid + 1;
    else hi = mid;
  }
  fault(s, "STORE_CORRUPT", "reference leaves its namespace");
  return NULL;
}

int route(Store *s, Routes *list, Slot *target, int used) {
  if (s->routes >= STORE_REFS) return fault(s, "STORE_LIMIT", "too many reference occurrences");
  Ref *r = reserve(s, sizeof *r);
  if (!r) return 0;
  s->routes++;
  r->target = target;
  r->transparent = used;
  if (list->tail) list->tail->next = r;
  else list->head = r;
  list->tail = r;
  return 1;
}

int load_names(Store *s) {
  sqlite3_stmt *q;
  if (!statement(s, &q, "SELECT coalesce(max(id),0) FROM names")) return 0;
  int rc = sqlite3_step(q);
  if (rc == SQLITE_ROW) {
    s->last = sqlite3_column_int64(q, 0);
    rc = sqlite3_step(q);
  }
  if (!finish(s, q, rc)) return 0;
  if (!statement(s, &q, "SELECT id,name,hash,role FROM names WHERE space=?1 ORDER BY id")) return 0;
  rc = bind_text(q, 1, s->space) ? sqlite3_step(q) : SQLITE_ERROR;
  while (rc == SQLITE_ROW) {
    if (s->count >= STORE_SLOTS) {
      fault(s, "STORE_LIMIT", "too many definitions in this namespace");
      break;
    }
    Slot *slot = &s->slot[s->count++];
    slot->index = UINT32_MAX;
    slot->id = sqlite3_column_int64(q, 0);
    slot->name = read_string(s, q, 1, STORE_LABEL);
    const char *id = read_string(s, q, 2, 65);
    int role_ok = sqlite3_column_type(q, 3) == SQLITE_INTEGER;
    int role = role_ok ? sqlite3_column_int(q, 3) : -1;
    if (slot->id <= 0 || !slot->name || !is_digest(id) || role < VALUE || role > PROOF ||
        slot->name[0] == '%' || core_reserved(slot->name) || cube_reserved(slot->name)) {
      fault(s, "STORE_CORRUPT", "invalid binding");
      break;
    }
    slot->role = (Role)role;
    memcpy(slot->old.hash, id, 65);
    memcpy(slot->version.hash, id, 65);
    rc = sqlite3_step(q);
  }
  if (!finish(s, q, rc)) return 0;
  if (!statement(s, &q, "SELECT r.owner,r.target,r.used FROM refs r JOIN names n ON n.id=r.owner "
       "WHERE n.space=?1 ORDER BY r.owner,r.seq")) return 0;
  rc = bind_text(q, 1, s->space) ? sqlite3_step(q) : SQLITE_ERROR;
  while (rc == SQLITE_ROW) {
    Slot *owner = slot_id(s, sqlite3_column_int64(q, 0));
    Slot *to = slot_id(s, sqlite3_column_int64(q, 1));
    if (!owner || !to || !route(s, &owner->prior, to, sqlite3_column_int(q, 2))) break;
    rc = sqlite3_step(q);
  }
  return finish(s, q, rc);
}

int persist(Store *s, Slot *slot) {
  sqlite3_stmt *q;
  if (!object_row(s, &slot->version)) return 0;
  if (!statement(s, &q, "INSERT INTO names(id,space,name,hash,role) VALUES(?1,?2,?3,?4,?5) "
      "ON CONFLICT(id) DO UPDATE SET hash=excluded.hash,role=excluded.role "
      "WHERE names.name=excluded.name AND names.space=excluded.space")) return 0;
  int bound = sqlite3_bind_int64(q, 1, slot->id) == SQLITE_OK && bind_text(q, 2, s->space) &&
              bind_text(q, 3, slot->name) && bind_text(q, 4, slot->version.hash) &&
              sqlite3_bind_int(q, 5, slot->role) == SQLITE_OK;
  if (!finish(s, q, bound ? sqlite3_step(q) : SQLITE_ERROR)) return 0;
  if (sqlite3_changes(s->db) != 1) return fault(s, "STORE_CONFLICT", "binding changed during update");
  if (!statement(s, &q, "DELETE FROM refs WHERE owner=?1")) return 0;
  bound = sqlite3_bind_int64(q, 1, slot->id) == SQLITE_OK;
  if (!finish(s, q, bound ? sqlite3_step(q) : SQLITE_ERROR)) return 0;
  if (!slot->refs.head) return 1;
  if (!statement(s, &q, "INSERT INTO refs(owner,seq,target,used) VALUES(?1,?2,?3,?4)")) return 0;
  int seq = 0, rc = SQLITE_DONE;
  for (Ref *p = slot->refs.head; p; p = p->next) {
    bound = sqlite3_reset(q) == SQLITE_OK && sqlite3_bind_int64(q, 1, slot->id) == SQLITE_OK &&
            sqlite3_bind_int(q, 2, seq++) == SQLITE_OK &&
            sqlite3_bind_int64(q, 3, p->target->id) == SQLITE_OK &&
            sqlite3_bind_int(q, 4, p->transparent) == SQLITE_OK;
    rc = bound ? sqlite3_step(q) : SQLITE_ERROR;
    if (rc != SQLITE_DONE) break;
  }
  return finish(s, q, rc);
}

/* This small, separate write is allowed only after rollback. Never
   mask the original fault if the database also refuses diagnostics. */
int record_detail(Store *s, char id[65]) {
  sqlite3_stmt *q = NULL;
  Diag *d = s->diag;
  if (!d->set || !sqlite3_get_autocommit(s->db)) return 0;
  detail_hash(d, id);
  if (sqlite3_prepare_v2(s->db, "INSERT INTO details(id,code,subject,message) VALUES(?1,?2,?3,?4) "
      "ON CONFLICT(id) DO NOTHING", -1, &q, NULL) != SQLITE_OK) return 0;
  int ok = bind_text(q, 1, id) && bind_text(q, 2, d->code) &&
           bind_text(q, 3, d->def) && bind_text(q, 4, d->msg) && sqlite3_step(q) == SQLITE_DONE;
  return sqlite3_finalize(q) == SQLITE_OK && ok;
}
