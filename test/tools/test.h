#ifndef USHER_TEST_TOOLS_H
#define USHER_TEST_TOOLS_H

#include <stdio.h>
#include <sys/types.h>

#define REQUIRE(x) do { if (!(x)) { \
  fprintf(stderr, "%s line %d in %s failed %s\n", __FILE__, __LINE__, folder, #x); \
  return 0; \
} } while (0)

extern char folder[];
extern const char *compiler;
int start(pid_t *pid, const char *const *args, const char *errors,
          const char *output, const int *input_pipe, const int *output_pipe);
int exited(pid_t pid, int status);
void reap_failed(pid_t pid);
int empty_file(const char *path);
int json_test(const char *json, const char *sql, const char *expected);
int wire_tests(void);

#endif
