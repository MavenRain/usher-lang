#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "store/internal.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *const suffix[] = {"", "-journal", "-wal", "-shm", NULL};

static int verified(Store *s) {
  sqlite3_stmt *q;
  if (!statement(s, &q, "PRAGMA journal_mode")) return 0;
  int rc = sqlite3_step(q);
  const char *answer = rc == SQLITE_ROW && sqlite3_column_type(q, 0) == SQLITE_TEXT ?
    (const char *)sqlite3_column_text(q, 0) : NULL;
  if (!answer || strcmp(answer, "delete")) fault(s, "STORE_EXPORT", "snapshot requires a journal");
  if (rc == SQLITE_ROW) rc = sqlite3_step(q);
  if (!finish(s, q, rc)) return 0;
  if (!statement(s, &q, "PRAGMA integrity_check")) return 0;
  rc = sqlite3_step(q);
  answer = rc == SQLITE_ROW && sqlite3_column_type(q, 0) == SQLITE_TEXT ?
    (const char *)sqlite3_column_text(q, 0) : NULL;
  if (!answer || strcmp(answer, "ok")) fault(s, "STORE_EXPORT", "snapshot integrity check failed");
  if (rc == SQLITE_ROW) rc = sqlite3_step(q);
  if (!finish(s, q, rc)) return 0;
  if (!statement(s, &q, "PRAGMA foreign_key_check")) return 0;
  rc = sqlite3_step(q);
  if (rc == SQLITE_ROW) fault(s, "STORE_EXPORT", "snapshot has a broken reference");
  if (!finish(s, q, rc)) return 0;
  if (!statement(s, &q, "SELECT hash,syntax,signature,core,display FROM objects")) return 0;
  while ((rc = sqlite3_step(q)) == SQLITE_ROW) {
    Object v = {0};
    if (sqlite3_column_type(q, 0) != SQLITE_TEXT) {
      fault(s, "STORE_EXPORT", "invalid object hash");
      break;
    }
    const char *id = (const char *)sqlite3_column_text(q, 0);
    if (sqlite3_column_bytes(q, 0) != 64 || !is_digest(id)) {
      fault(s, "STORE_EXPORT", "invalid object hash");
      break;
    }
    memcpy(v.hash, id, 65);
    Arena a;
    arena_init(&a, 32u << 20);
    Store check = *s;
    check.arena = &a;
    int ok = read_object(&check, q, 1, &v);
    arena_release(&a);
    if (!ok) break;
  }
  return finish(s, q, rc);
}

static int copy_database(Store *s, const char *temp) {
  Store check = *s;
  check.db = NULL;
  int ok = sqlite3_open_v2(temp, &check.db, SQLITE_OPEN_READWRITE, NULL) == SQLITE_OK;
  if (ok) {
    sqlite3_backup *copy = sqlite3_backup_init(check.db, "main", s->db, "main");
    if (!copy) ok = 0;
    else {
      int rc = sqlite3_backup_step(copy, -1);
      ok = sqlite3_backup_finish(copy) == SQLITE_OK && rc == SQLITE_DONE;
    }
  }
  if (ok) ok = execute(&check, "PRAGMA journal_mode=DELETE");
  if (check.db && sqlite3_close(check.db) != SQLITE_OK) ok = 0;
  check.db = NULL;
  if (ok) ok = sqlite3_open_v2(temp, &check.db, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK;
  if (ok) ok = execute(&check, "PRAGMA trusted_schema=OFF") && verified(&check);
  if (check.db && sqlite3_close(check.db) != SQLITE_OK) ok = 0;
  return ok || fault(s, "STORE_EXPORT", "cannot verify and close the snapshot");
}

static int available(const char *dest, char *path, size_t cap) {
  struct stat st;
  for (int i = 0; suffix[i]; ++i) {
    snprintf(path, cap, "%s%s", dest, suffix[i]);
    if (!lstat(path, &st) || errno != ENOENT) return 0;
  }
  return 1;
}

/* The final name is created only after SQLite has closed the copy.
   A hard link in the destination directory cannot replace another file. */
int snapshot(Store *s, const char *dest) {
  size_t n = strlen(dest);
  if (!n || n > 4096) return fault(s, "STORE_EXPORT", "invalid export path");
  size_t cap = n + 48;
  char *dir = reserve(s, cap), *temp = reserve(s, cap), *path = reserve(s, cap);
  if (!dir || !temp || !path) return 0;
  if (!available(dest, path, cap)) return fault(s, "STORE_EXPORT", "destination or journal exists");
  snprintf(dir, cap, "%s.tmp.XXXXXX", dest);
  if (!mkdtemp(dir)) return fault(s, "STORE_EXPORT", "cannot create the snapshot directory");
  snprintf(temp, cap, "%s/copy.db", dir);
  int fd = open(temp, O_WRONLY | O_CREAT | O_EXCL, 0600);
  int ok = fd >= 0 && !close(fd) && copy_database(s, temp)
           && available(dest, path, cap) && !link(temp, dest);
  int clean = 1;
  for (int i = 0; suffix[i]; ++i) {
    snprintf(path, cap, "%s%s", temp, suffix[i]);
    if (unlink(path) && errno != ENOENT) clean = 0;
  }
  if (rmdir(dir) || !clean) return fault(s, "STORE_EXPORT", "cannot clean up the temporary snapshot");
  return ok || fault(s, "STORE_EXPORT", "the destination must be a new file");
}
