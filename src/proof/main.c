/* Private offline proof interface. No callbacks or implicit publication. */
#define _POSIX_C_SOURCE 200809L
#include "proof/proof.h"

#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int usage(void) {
  fputs("usage: execution prove KIND SOURCE ENTRY TRACE PUBLIC PROOF EVIDENCE RESULT\n"
        "       execution verify KIND SOURCE ENTRY PUBLIC PROOF\n"
        "       execution open-evidence KIND SOURCE ENTRY PUBLIC EVIDENCE\n"
        "       execution open-result KIND SOURCE ENTRY PUBLIC RESULT\n"
        "KIND is scalar or draft. Keep TRACE, EVIDENCE and RESULT private.\n", stderr);
  return 2;
}

static int fail(int code, const char *why) {
  fprintf(stderr, "execution: %s\n", why);
  return code;
}

static int input(const char *path, unsigned char *bytes, size_t bound, size_t *actual) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  size_t n = fread(bytes, 1, bound, f);
  int ok = fgetc(f) == EOF && !ferror(f) && (actual || n == bound);
  if (actual) *actual = n;
  return !fclose(f) && ok;
}

static int write_all(int fd, const unsigned char *buf, size_t len) {
  while (len > 0) {
    ssize_t n = write(fd, buf, len);
    if (n < 0) {
      if (errno == EINTR) continue;
      return 0;
    }
    if (n == 0) return 0;
    buf += (size_t)n;
    len -= (size_t)n;
  }
  return 1;
}

/* Work in a user-owned private directory. Claim all four new names
   exclusively before writing. Leave existing objects untouched.
   Return 0 on success, 1 on open/fstat failure, 2 on write/close failure. */
static int write_outputs(char **paths, const unsigned char *const *buffers, const size_t *sizes) {
  int fd[4], status = 0;
  unsigned count = 0;
  struct stat identity[4];
  for (; count < 4; count++) {
    do {
      fd[count] = open(paths[count], O_WRONLY | O_EXCL | O_CREAT, 0600);
    } while (fd[count] < 0 && errno == EINTR);
    if (fd[count] < 0) {
      status = 1;
      break;
    }
    if (fstat(fd[count], &identity[count])) {
      close(fd[count]);
      status = 1;
      break;
    }
  }
  for (unsigned i = 0; i < count; i++) {
    if (!status && !write_all(fd[i], buffers[i], sizes[i])) status = 2;
    if (close(fd[i]) && !status) status = 2;
  }
  if (status) {
    for (unsigned i = 0; i < count; i++) {
      struct stat current;
      if (!lstat(paths[i], &current) && current.st_dev == identity[i].st_dev &&
          current.st_ino == identity[i].st_ino) unlink(paths[i]);
    }
  }
  return status;
}

static int create(const Program *p, char **args) {
  unsigned char trace[224], pub[176], keys[80], evidence[256], result[48];
  Proof proof;
  if (!input(args[0], trace, sizeof trace, NULL)) return fail(2, "need a 224-byte trace");
  for (unsigned i = 1; i <= 4; i++) {
    struct stat present;
    if (!lstat(args[i], &present) || errno != ENOENT)
      return fail(2, "need four new writable paths");
    for (unsigned j = 1; j < i; j++)
      if (!strcmp(args[i], args[j])) return fail(2, "need four new writable paths");
  }
  if (!prove_execution(p, trace, keys, pub, &proof)) return fail(1, "cannot prove recording");
  memcpy(evidence, trace, 216);
  memcpy(evidence + 216, keys, 40);
  memcpy(result, trace + 216, 8);
  memcpy(result + 8, keys + 40, 40);
  const unsigned char *buffers[] = {pub, proof.data, evidence, result};
  const size_t sizes[] = {sizeof pub, proof.size, sizeof evidence, sizeof result};
  int status = write_outputs(args + 1, buffers, sizes);
  free_proof(&proof);
  if (!status) return 0;
  return fail(2, status == 1 ? "need four new writable paths" : "cannot write outputs");
}

static int inspect(const Program *p, const char *mode, char **args) {
  unsigned char pub[176], data[256];
  if (!input(args[0], pub, sizeof pub, NULL)) return fail(2, "need a 176-byte statement");
  if (!strcmp(mode, "verify")) {
    Proof proof = {0};
    proof.data = malloc(proof_limit());
    if (!proof.data) return fail(2, "no room for proof");
    int rc = 0;
    if (!input(args[1], proof.data, proof_limit(), &proof.size))
      rc = fail(2, "cannot read bounded proof");
    else if (!verify_execution(p, pub, &proof)) rc = fail(1, "proof rejected");
    free_proof(&proof);
    return rc;
  }
  int result = !strcmp(mode, "open-result");
  size_t n = result ? 8 : 216;
  if (!input(args[1], data, n + 40, NULL)) return fail(2, "cannot read opening");
  return open_record(p, pub, result, data, data+n) ? 0 : fail(1, "opening rejected");
}

int main(int argc, char **argv) {
  if (argc < 2) return usage();
  int proving = !strcmp(argv[1], "prove");
  if (argc != (proving ? 10 : 7) ||
      (!proving && strcmp(argv[1], "verify") && strcmp(argv[1], "open-result") &&
       strcmp(argv[1], "open-evidence"))) return usage();
  int draft = !strcmp(argv[2], "draft");
  if (!draft && strcmp(argv[2], "scalar")) return usage();
  CheckedUnit unit;
  Program p;
  Diag d;
  diag_init(&d);
  if (!check_unit(&unit, argv[3], draft, &d) || !select_program(&unit, argv[4], &p, &d)) {
    diag_print(&d, stderr);
    close_unit(&unit);
    return 1;
  }
  int status = proving ? create(&p, argv + 5) : inspect(&p, argv[1], argv + 5);
  close_unit(&unit);
  if (!status) puts("ok");
  return status;
}
