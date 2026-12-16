#define _POSIX_C_SOURCE 200809L
#include "store/internal.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

/* Keep OS paths out of the identities. Never initialize a foreign file. */
#define APP_ID 0x55534852
#define VERSION 1

static const char schema[] =
  "PRAGMA application_id=0x55534852;"
  "PRAGMA user_version=1;"
  "CREATE TABLE objects(hash TEXT PRIMARY KEY,syntax BLOB NOT NULL,"
  "signature BLOB NOT NULL,core BLOB NOT NULL,display TEXT NOT NULL) WITHOUT ROWID;"
  "CREATE TABLE names(id INTEGER PRIMARY KEY,space TEXT NOT NULL,name TEXT NOT NULL,"
  "hash TEXT NOT NULL REFERENCES objects(hash),role INTEGER NOT NULL CHECK(role BETWEEN 0 AND 3),"
  "UNIQUE(space,name));"
  "CREATE INDEX by_hash ON names(space,hash);"
  "CREATE TABLE refs(owner INTEGER REFERENCES names(id),seq INTEGER,"
  "target INTEGER NOT NULL REFERENCES names(id),used INTEGER NOT NULL CHECK(used IN (0,1)),"
  "PRIMARY KEY(owner,seq)) WITHOUT ROWID;"
  "CREATE INDEX by_target ON refs(target,owner);"
  "CREATE TABLE details(id TEXT PRIMARY KEY,code TEXT NOT NULL,subject TEXT NOT NULL,"
  "message TEXT NOT NULL) WITHOUT ROWID;";

static int scalar(Store *s, const char *sql, int *n) {
  sqlite3_stmt *q;
  if (!statement(s, &q, sql)) return 0;
  int rc = sqlite3_step(q);
  if (rc == SQLITE_ROW) {
    *n = sqlite3_column_int(q, 0);
    rc = sqlite3_step(q);
  } else if (rc == SQLITE_DONE) fault(s, "STORE_FORMAT", "cannot read store metadata");
  return finish(s, q, rc);
}

static uint32_t header_u32(const unsigned char *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* Verify existing non-empty files before SQLite opens them so read-only
   commands never recover hot journals or create side files on foreign DBs. */
static int inspect_header(Store *s, const char *path, int create, int *is_wal) {
  *is_wal = 0;
  int fd = open(path, O_RDONLY);
  if (fd < 0) return 1;
  struct stat st;
  if (fstat(fd, &st) != 0) {
    close(fd);
    return 1;
  }
  if (!S_ISREG(st.st_mode)) {
    close(fd);
    return fault(s, "STORE_FORMAT", "expected an usher-lang v1 store");
  }
  if (st.st_size == 0) {
    close(fd);
    return create ? 1 : fault(s, "STORE_FORMAT", "expected an usher-lang v1 store");
  }
  unsigned char hdr[100];
  size_t got = 0;
  while (got < sizeof hdr) {
    ssize_t n = read(fd, hdr + got, sizeof hdr - got);
    if (n < 0) {
      if (errno == EINTR) continue;
      close(fd);
      return 1;
    }
    if (n == 0) break;
    got += (size_t)n;
  }
  close(fd);
  if (got < sizeof hdr || memcmp(hdr, "SQLite format 3\0", 16) != 0 ||
      header_u32(hdr + 60) != VERSION || header_u32(hdr + 68) != APP_ID)
    return fault(s, "STORE_FORMAT", "expected an usher-lang v1 store");
  *is_wal = (hdr[18] == 2 && hdr[19] == 2);
  return 1;
}

static int connect_db(Store *s, const char *path, int flags, int writing) {
  if (sqlite3_open_v2(path, &s->db, flags, NULL) != SQLITE_OK) return sql_fail(s);
  sqlite3_limit(s->db, SQLITE_LIMIT_LENGTH, 16 << 20);
  if (sqlite3_busy_timeout(s->db, 2000) != SQLITE_OK ||
      !execute(s, "PRAGMA trusted_schema=OFF; PRAGMA foreign_keys=ON")) return sql_fail(s);
  if (!writing && !execute(s, "PRAGMA query_only=ON")) return 0;
  int app = 0, version = 0, tables = 0;
  if (!scalar(s, "PRAGMA application_id", &app) ||
      !scalar(s, "PRAGMA user_version", &version)) return 0;
  if ((flags & SQLITE_OPEN_CREATE) && (app != APP_ID || version != VERSION)) {
    if (!execute(s, "BEGIN IMMEDIATE")) return 0;
    int ok = scalar(s, "PRAGMA application_id", &app) &&
             scalar(s, "PRAGMA user_version", &version) &&
             scalar(s, "SELECT count(*) FROM sqlite_master", &tables);
    if (ok && !app && !version && !tables) {
      ok = execute(s, schema);
      if (ok) {
        app = APP_ID;
        version = VERSION;
      }
    }
    if (!ok || !execute(s, "COMMIT")) {
      if (!sqlite3_get_autocommit(s->db)) execute(s, "ROLLBACK");
      return 0;
    }
  }
  if (app != APP_ID || version != VERSION)
    return fault(s, "STORE_FORMAT", "expected an usher-lang v1 store");
  return !writing || execute(s, "PRAGMA journal_mode=WAL");
}

static int open_db(Store *s, const char *path, int writing, int create) {
  int flags = writing ? SQLITE_OPEN_READWRITE : SQLITE_OPEN_READONLY;
  int is_wal = 0;
  if (create) flags |= SQLITE_OPEN_CREATE;
  if (!*path || !strcmp(path, ":memory:")) return fault(s, "STORE_FORMAT", "a store needs a file");
  if (!inspect_header(s, path, create, &is_wal)) return 0;
  if (connect_db(s, path, flags, writing)) return 1;
  if (writing || !s->db || !is_wal) return 0;
  /* Some SQLite builds need write access to create missing WAL side
     files on first read. Keep SQL query-only and never create a main
     file here. Treating the live store as immutable could miss a commit. */
  int rc = sqlite3_errcode(s->db);
  if (rc != SQLITE_CANTOPEN && rc != SQLITE_READONLY) return 0;
  if (sqlite3_close(s->db) != SQLITE_OK) return 0;
  s->db = NULL;
  diag_init(s->diag);
  return connect_db(s, path, SQLITE_OPEN_READWRITE, 0);
}

int namespace_name(Store *s, const char *name) {
  TokenList tokens;
  size_t len = strlen(name);
  if (!len || len >= STORE_LABEL || is_digest(name))
    return fault(s, "REFUSE_NAME", "expected a name of 1 to 255 bytes distinct from a hash");
  Diag tmp;
  diag_init(&tmp);
  if (!lex_source(s->arena, "name", name, len, &tokens, &tmp) || tokens.count != 2 ||
      tokens.items[0].kind != TOK_IDENT || tokens.items[0].len != len)
    return fault(s, "REFUSE_NAME", "expected one identifier");
  return 1;
}

int rename_slot(Store *s, const char *from, const char *to) {
  DeclList domain;
  Machine m;
  s->subject = to;
  if (!namespace_name(s, to) ||
      !front_load(s->arena, "rename", "", 0, &domain, s->diag) ||
      !check_program(s->arena, &domain, &m, s->diag) || !check_new_name(&m, to)) return 0;
  sqlite3_stmt *q;
  if (!strcmp(from, to)) {
    if (!statement(s, &q, "SELECT 1 FROM names WHERE space=?1 AND name=?2")) return 0;
    int bound = bind_text(q, 1, s->space) && bind_text(q, 2, from);
    int rc = bound ? sqlite3_step(q) : SQLITE_ERROR;
    if (rc == SQLITE_ROW) {
      fault(s, "REFUSE_NAME", "name is already in use");
      rc = sqlite3_step(q);
    } else if (rc == SQLITE_DONE) {
      s->subject = from;
      fault(s, "STORE_NOT_FOUND", "no such name");
    }
    return finish(s, q, rc);
  }
  if (!statement(s, &q, "UPDATE names SET name=?3 WHERE space=?1 AND name=?2")) return 0;
  int bound = bind_text(q, 1, s->space) && bind_text(q, 2, from) && bind_text(q, 3, to);
  int rc = bound ? sqlite3_step(q) : SQLITE_ERROR;
  if (rc == SQLITE_CONSTRAINT) fault(s, "REFUSE_NAME", "name is already in use");
  if (!finish(s, q, rc)) return 0;
  if (sqlite3_changes(s->db) != 1) {
    s->subject = from;
    return fault(s, "STORE_NOT_FOUND", "no such name");
  }
  strcpy(s->summary, "renamed=1");
  return 1;
}

static int usage(void) {
  fputs("usage: langc --db FILE [--namespace NAME] COMMAND\n"
        "  add PROG [--test NAME | --contract NAME]...\n"
        "  rename FROM TO\n"
        "  query hash|name|type|refs|callers|dependents|matches|detail KEY\n"
        "  eval NAME_OR_HASH [ARGS...]\n"
        "  export NEW_FILE\n", stderr);
  return 2;
}

static int command_error(const Diag *diag) {
  const char *code = diag->code;
  return code && (!strcmp(code, "USAGE") || !strcmp(code, "EVAL_ARGS") ||
                  !strcmp(code, "IO") || !strcmp(code, "IO_SIZE"));
}

int store_command(Arena *arena, int argc, char **argv, Diag *diag) {
  Store s = {0};
  s.diag = diag;
  s.arena = arena;
  s.space = "main";
  if (argc < 3) return usage();
  const char *file = *argv++;
  argc--;
  if (!strcmp(argv[0], "--namespace")) {
    if (argc < 4) return usage();
    s.space = argv[1];
    argc -= 2;
    argv += 2;
  }
  int add = !strcmp(argv[0], "add"), rename = !strcmp(argv[0], "rename");
  int read = !strcmp(argv[0], "query"), eval = !strcmp(argv[0], "eval");
  int copy = !strcmp(argv[0], "export"), writing = add || rename;
  if (!(add || rename || read || eval || copy) || ((read || rename) && argc != 3) ||
      (copy && argc != 2) || (add && argc % 2)) return usage();
  if (add) {
    for (int i = 2; i < argc; i += 2) {
      if (strcmp(argv[i], "--test") && strcmp(argv[i], "--contract")) {
        diag_fail(diag, "USAGE", NULL, "expected --test or --contract");
        diag_print(diag, stderr);
        return usage();
      }
    }
  }
  if (read && !valid_query_form(argv[1])) {
    diag_fail(diag, "USAGE", NULL, "unknown query form");
    diag_print(diag, stderr);
    return usage();
  }

  int opened = namespace_name(&s, s.space) && open_db(&s, file, writing, add);
  int ok = opened;
  char id[65] = "";
  if (ok && copy) {
    ok = snapshot(&s, argv[1]);
  } else if (ok && (ok = execute(&s, writing ? "BEGIN IMMEDIATE" : "BEGIN"))) {
    if (add) ok = update(&s, argc - 1, argv + 1);
    else if (rename) ok = rename_slot(&s, argv[1], argv[2]);
    else if (read) ok = query(&s, argv[1], argv[2]);
    else ok = stored_eval(&s, argc - 1, argv + 1);
    ok = ok && !diag->set && execute(&s, "COMMIT");
  }
  if (!ok) {
    if (!diag->set) fault(&s, "STORE_CHECK", "the stored program was refused");
    if (s.db && !sqlite3_get_autocommit(s.db)) execute(&s, "ROLLBACK");
    if (opened && writing && !command_error(diag) && !record_detail(&s, id)) id[0] = 0;
  }
  if (s.db && sqlite3_close(s.db) != SQLITE_OK) ok = fault(&s, "STORE_SQL", "cannot close the store");
  if (!ok) {
    diag_print(diag, stderr);
    if (*id) fprintf(stderr, "detail %s\n", id);
    return command_error(diag) ? 2 : 1;
  }
  if (*s.summary) puts(s.summary);
  return 0;
}
