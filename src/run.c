/* The simulator is an independent checked unit. No user name can
   shadow its definitions, and it has no privileged vocabulary. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include "front/check.h"
#include "front/front.h"
#include "front/lower.h"
#include "run.h"

extern const unsigned char provider_source[];
extern const size_t provider_source_len;
extern char **environ;

int provider_program(Arena *arena, IrProgram *provider, Diag *diag) {
  DeclList list;
  Machine m;
  if (provider_source_len > SOURCE_MAX_BYTES)
    return diag_fail(diag, "IO_SIZE", NULL, "provider source too large");
  if (!front_load(arena, "provider/simulator.lang", (const char *)provider_source,
                  provider_source_len, &list, diag) ||
      !check_program(arena, &list, &m, diag) || !lower_program(&m, provider)) return 0;
  if (arena->limit_bytes - arena->used_bytes < ((size_t)16 << 20))
    return diag_fail(diag, "SAFETY_BOUND", NULL, "insufficient evaluation space");
  return 1;
}

/* Validate the actual bytes before touching the destination. Feed a
   private stream directly to the pinned validator without a shell. */
int validate_module(FILE *module, Diag *diag) {
  char *args[] = {"wasm-validate", "--disable-mutable-globals", "--disable-multi-value",
                  "--disable-saturating-float-to-int", "--disable-sign-extension",
                  "--disable-bulk-memory", "--disable-reference-types", "--disable-simd", "-", NULL};
  posix_spawn_file_actions_t files;
  pid_t child;
  int status, rc;
  if (fflush(module) || fseek(module, 0, SEEK_SET) || posix_spawn_file_actions_init(&files))
    return diag_fail(diag, "IO", NULL, "cannot prepare validation");
  rc = posix_spawn_file_actions_adddup2(&files, fileno(module), STDIN_FILENO);
  if (!rc) rc = posix_spawnp(&child, args[0], &files, NULL, args, environ);
  posix_spawn_file_actions_destroy(&files);
  if (rc) return diag_fail(diag, "IO", NULL, "cannot run wasm-validate");
  while (waitpid(child, &status, 0) < 0)
    if (errno != EINTR) return diag_fail(diag, "IO", NULL, "cannot wait for wasm-validate");
  if (!WIFEXITED(status) || WEXITSTATUS(status))
    return diag_fail(diag, "RUN_VALIDATE", NULL, "invalid executable or validator failure");
  return 1;
}

/* Write a sibling temporary file and rename it over the destination.
   A failed write removes the temporary file and keeps the old output. */
static int publish(FILE *module, const char *path, Diag *diag) {
  unsigned char buf[8192];
  char tmp[4096];
  int len = snprintf(tmp, sizeof tmp, "%s.tmp", path);
  if (len < 0 || (size_t)len >= sizeof tmp)
    return diag_fail(diag, "IO", NULL, "cannot open '%s'", path);
  if (fseek(module, 0, SEEK_SET)) return diag_fail(diag, "IO", NULL, "cannot rewind module");
  FILE *out = fopen(tmp, "wb");
  if (!out) return diag_fail(diag, "IO", NULL, "cannot open '%s'", path);
  size_t n;
  int ok = 1;
  while (ok && (n = fread(buf, 1, sizeof buf, module)) != 0)
    ok = fwrite(buf, 1, n, out) == n;
  if (fclose(out) || !ok || ferror(module) || rename(tmp, path)) {
    remove(tmp);
    return diag_fail(diag, "IO", NULL, "cannot write '%s'", path);
  }
  return 1;
}

int build_run(Arena *arena, const IrProgram *user, const char *entry,
              const char *path, RunFormat format, Diag *diag) {
  IrProgram provider;
  if (!provider_program(arena, &provider, diag)) return 1;
  FILE *module = tmpfile();
  if (!module) return diag_fail(diag, "IO", NULL, "cannot buffer module") + 2;
  int status = 0;
  if (!write_run(user, entry, &provider, module, diag)) status = ferror(module) ? 2 : 1;
  else if (!validate_module(module, diag)) status = 2;
  else if (format == RUN_COMPONENT) return publish_component(module, path, diag) ? 0 : 2;
  else if (!publish(module, path, diag)) status = 2;
  if (fclose(module) && !status)
    return diag_fail(diag, "IO", NULL, "cannot close module") + 2;
  return status;
}
