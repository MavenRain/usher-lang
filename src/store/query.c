#include "store/internal.h"

int resolve_id(Store *s, const char *key, char id[65]) {
  s->subject = key;
  if (is_digest(key)) {
    memcpy(id, key, 65);
    return 1;
  }
  sqlite3_stmt *q;
  if (!statement(s, &q, "SELECT hash FROM names WHERE space=?1 AND name=?2")) return 0;
  int bound = bind_text(q, 1, s->space) && bind_text(q, 2, key);
  int rc = bound ? sqlite3_step(q) : SQLITE_ERROR;
  if (rc == SQLITE_DONE) fault(s, "STORE_NOT_FOUND", "unknown definition");
  if (rc == SQLITE_ROW) {
    const char *hash = sqlite3_column_type(q, 0) == SQLITE_TEXT ?
      (const char *)sqlite3_column_text(q, 0) : NULL;
    if (!hash || sqlite3_column_bytes(q, 0) != 64 || !is_digest(hash))
      fault(s, "STORE_CORRUPT", "bad definition hash");
    else memcpy(id, hash, 65);
    rc = sqlite3_step(q);
  }
  return finish(s, q, rc);
}

static int detail(Store *s, const char *key) {
  sqlite3_stmt *q;
  if (!statement(s, &q, "SELECT code,subject,message FROM details WHERE id=?1")) return 0;
  int rc = bind_text(q, 1, key) ? sqlite3_step(q) : SQLITE_ERROR;
  if (rc == SQLITE_DONE) fault(s, "STORE_NOT_FOUND", "unknown detail ID");
  if (rc == SQLITE_ROW) {
    Diag d;
    diag_init(&d);
    int types_ok = sqlite3_column_type(q, 0) == SQLITE_TEXT &&
                   sqlite3_column_type(q, 1) == SQLITE_TEXT &&
                   sqlite3_column_type(q, 2) == SQLITE_TEXT;
    const char *code = types_ok ? (const char *)sqlite3_column_text(q, 0) : NULL;
    const char *name = types_ok ? (const char *)sqlite3_column_text(q, 1) : NULL;
    const char *message = types_ok ? (const char *)sqlite3_column_text(q, 2) : NULL;
    int clen = code ? sqlite3_column_bytes(q, 0) : -1;
    int nlen = name ? sqlite3_column_bytes(q, 1) : -1;
    int mlen = message ? sqlite3_column_bytes(q, 2) : -1;
    if (code && name && message &&
        clen > 0 && !memchr(code, 0, (size_t)clen) &&
        nlen >= 0 && nlen < (int)sizeof d.def && !memchr(name, 0, (size_t)nlen) &&
        mlen >= 0 && mlen < (int)sizeof d.msg && !memchr(message, 0, (size_t)mlen)) {
      char id[65];
      diag_fail(&d, code, name, "%s", message);
      detail_hash(&d, id);
      if (!strcmp(id, key)) {
        if (fprintf(stdout, "langc: %s: %s: %s\n", d.code, d.def, d.msg) < 0 || fflush(stdout))
          fault(s, "IO", "cannot print the diagnostic");
      } else fault(s, "STORE_CORRUPT", "diagnostic does not match its ID");
    } else fault(s, "STORE_CORRUPT", "invalid diagnostic");
    rc = sqlite3_step(q);
  }
  return finish(s, q, rc);
}

/* A name selects one binding. A hash selects all live bindings with
   that content. A recursive UNION visits each dependent only once. */
#define ROOTS "WITH RECURSIVE roots(id) AS (SELECT id FROM names WHERE space=?1 " \
              "AND ((?3=1 AND hash=?2) OR (?3=0 AND name=?2))) "

static const char *form_sql(const char *form) {
  if (!strcmp(form, "name"))
    return "SELECT name FROM names WHERE space=?1 AND hash=?2 ORDER BY name";
  if (!strcmp(form, "matches"))
    return "SELECT n.name FROM names n JOIN objects o ON n.hash=o.hash WHERE n.space=?1 "
           "AND o.signature=(SELECT signature FROM objects WHERE hash=?2) ORDER BY n.name";
  if (!strcmp(form, "refs"))
    return ROOTS "SELECT n.name, max(r.used) FROM roots JOIN refs r ON r.owner=roots.id "
           "JOIN names n ON n.id=r.target WHERE n.space=?1 GROUP BY n.name ORDER BY n.name";
  if (!strcmp(form, "callers"))
    return ROOTS "SELECT DISTINCT n.name FROM roots JOIN refs r ON r.target=roots.id "
           "JOIN names n ON n.id=r.owner WHERE n.space=?1 ORDER BY n.name";
  if (!strcmp(form, "dependents"))
    return ROOTS ", closure(id) AS (SELECT owner FROM refs JOIN roots ON target=roots.id "
           "UNION SELECT owner FROM refs JOIN closure ON target=closure.id) "
           "SELECT n.name FROM names n JOIN closure ON n.id=closure.id WHERE n.space=?1 ORDER BY n.name";
  return NULL;
}

int valid_query_form(const char *form) {
  return !strcmp(form, "detail") || !strcmp(form, "hash") || !strcmp(form, "type") ||
         form_sql(form) != NULL;
}

int query(Store *s, const char *form, const char *key) {
  if (!valid_query_form(form)) return fault(s, "USAGE", "unknown query form");
  if (!strcmp(form, "detail")) return detail(s, key);
  Object v = {0};
  if (!resolve_id(s, key, v.hash) || !fetch(s, &v)) return 0;
  if (!strcmp(form, "hash"))
    return (puts(v.hash) >= 0 && !fflush(stdout)) || fault(s, "IO", "cannot print the hash");
  if (!strcmp(form, "type"))
    return (puts(v.display) >= 0 && !fflush(stdout)) || fault(s, "IO", "cannot print the type");
  const char *sql = form_sql(form);
  if (!sql) return fault(s, "USAGE", "unknown query form");
  sqlite3_stmt *q;
  if (!statement(s, &q, sql)) return 0;
  int graph = sqlite3_bind_parameter_count(q) == 3;
  int bound = bind_text(q, 1, s->space) && bind_text(q, 2, graph ? key : v.hash) &&
              (!graph || sqlite3_bind_int(q, 3, is_digest(key)) == SQLITE_OK);
  int rc = bound ? sqlite3_step(q) : SQLITE_ERROR;
  while (rc == SQLITE_ROW) {
    const char *name = sqlite3_column_type(q, 0) == SQLITE_TEXT ?
      (const char *)sqlite3_column_text(q, 0) : NULL;
    if (!name) {
      fault(s, "STORE_CORRUPT", "missing reference name");
      break;
    }
    int result = sqlite3_column_count(q) == 1 ? puts(name) :
      printf("%s %s\n", name, sqlite3_column_int(q, 1) ? "transparent" : "opaque");
    if (result < 0) {
      fault(s, "IO", "cannot write query result");
      break;
    }
    rc = sqlite3_step(q);
  }
  if (!finish(s, q, rc)) return 0;
  return !fflush(stdout) || fault(s, "IO", "cannot write query result");
}
