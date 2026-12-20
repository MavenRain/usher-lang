/* Build a synchronous component around the validated run module.
   Only the fixed adapter is parsed as text. The program stays binary. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "run.h"

extern char **environ;
extern const unsigned char adapter_source[], world_source[];
extern const size_t adapter_source_len, world_source_len;

static int tool(char **args, const char *step, Diag *diag) {
  pid_t child;
  int status;
  if (posix_spawnp(&child, args[0], NULL, NULL, args, environ))
    return diag_fail(diag, "IO", NULL, "cannot run wasm-tools for %s", step);
  while (waitpid(child, &status, 0) < 0)
    if (errno != EINTR) return diag_fail(diag, "IO", NULL, "cannot wait for wasm-tools");
  if (!WIFEXITED(status) || WEXITSTATUS(status))
    return diag_fail(diag, "COMPONENT_TOOL", NULL, "wasm-tools failed at %s", step);
  return 1;
}

static int save(const char *name, const unsigned char *bytes, size_t size) {
  FILE *f = fopen(name, "wb");
  if (!f) return 0;
  int ok = fwrite(bytes, 1, size, f) == size;
  return !fclose(f) && ok;
}

static int copy(FILE *in, FILE *out, size_t size) {
  unsigned char buf[8192];
  while (size) {
    size_t n = size < sizeof buf ? size : sizeof buf;
    if (fread(buf, 1, n, in) != n || fwrite(buf, 1, n, out) != n) return 0;
    size -= n;
  }
  return fgetc(in) == EOF && !ferror(in);
}

/* Check the component header and the first section, an empty core
   module. Replace its unsigned LEB length and its eight-byte body.
   Section indices in the rest of the component stay unchanged. */
static int fill(FILE *core, FILE *adapter, FILE *out) {
  static const unsigned char prefix[] = {
    0, 'a', 's', 'm', 13, 0, 1, 0, 1, 8, 0, 'a', 's', 'm', 1, 0, 0, 0
  };
  unsigned char header[sizeof prefix];
  if (fseek(core, 0, SEEK_END) || fseek(adapter, 0, SEEK_END)) return 0;
  long size = ftell(core), total = ftell(adapter);
  if (size < 8 || size >= 48L * 1024 * 1024 || total <= (long)sizeof header || total > 65536 ||
      fseek(core, 0, SEEK_SET) || fseek(adapter, 0, SEEK_SET) ||
      fread(header, 1, sizeof header, adapter) != sizeof header ||
      memcmp(header, prefix, sizeof header) || fwrite(header, 1, 9, out) != 9) return 0;
  unsigned long n = (unsigned long)size;
  do {
    int byte = (int)(n & 127);
    n >>= 7;
    if (fputc(n ? byte | 128 : byte, out) == EOF) return 0;
  } while (n);
  return copy(core, out, (size_t)size) && copy(adapter, out, (size_t)total - sizeof header);
}

static int wrap(FILE *module, const char *binary, const char *result, Diag *diag) {
  FILE *adapter = fopen(binary, "rb");
  FILE *out = adapter ? fopen(result, "wb") : NULL;
  int ok = out && fill(module, adapter, out);
  if (out && fclose(out)) ok = 0;
  if (adapter && fclose(adapter)) ok = 0;
  return ok || diag_fail(diag, "COMPONENT_WRAP", NULL, "cannot assemble the component");
}

int publish_component(FILE *module, const char *path, Diag *diag) {
  /* Private files beside the destination keep rename on one filesystem.
     Prefix relative names so a leading dash cannot introduce an option. */
  char dir[4096], wat[4128], wit[4128], binary[4128], result[4128];
  if (!*path || strlen(path) >= sizeof dir) {
    fclose(module);
    return diag_fail(diag, "IO", NULL, "invalid component path");
  }
  const char *slash = strrchr(path, '/');
  int n = snprintf(dir, sizeof dir, "%s%.*s.usher-XXXXXX", *path == '/' ? "" : "./",
                   slash ? (int)(slash + 1 - path) : 0, path);
  if (n < 0 || (size_t)n >= sizeof dir || !mkdtemp(dir)) {
    fclose(module);
    return diag_fail(diag, "IO", NULL, "cannot prepare component directory");
  }
  snprintf(wat, sizeof wat, "%s/session.wat", dir);
  snprintf(wit, sizeof wit, "%s/world.wit", dir);
  snprintf(binary, sizeof binary, "%s/template.wasm", dir);
  snprintf(result, sizeof result, "%s/session.wasm", dir);
  char *parse[] = {"wasm-tools", "parse", wat, "-o", binary, NULL};
  char *validate[] = {"wasm-tools", "validate", "--features=-all,wasm2,component-model", result, NULL};
  char *targets[] = {"wasm-tools", "component", "targets", "--world", "session", wit, result, NULL};
  int ok = save(wat, adapter_source, adapter_source_len) && save(wit, world_source, world_source_len);
  if (!ok) diag_fail(diag, "IO", NULL, "cannot save component inputs");
  if (ok) ok = tool(parse, "parse", diag) && wrap(module, binary, result, diag);
  if (fclose(module) && ok) ok = diag_fail(diag, "IO", NULL, "cannot close module");
  if (ok) ok = tool(validate, "validate", diag) && tool(targets, "targets", diag);
  if (ok && rename(result, path))
    ok = diag_fail(diag, "IO", NULL, "cannot publish component");
  unlink(result);
  unlink(binary);
  unlink(wit);
  unlink(wat);
  rmdir(dir);
  return ok;
}
