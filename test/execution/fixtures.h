#ifndef EXECUTION_FIXTURES_H
#define EXECUTION_FIXTURES_H

#include <stddef.h>

enum Example {
  ADDITION, INVALID_FLAG, RECEIPT, LOST_BEFORE, LOST_AFTER, EARLY_ERROR,
  LATE_ERROR, NESTED, REPEATED, MALFORMED, POLICY_STOP, BAD_TEXT,
  NO_PRIMITIVE, SHARED_BOOK, DETACHED, EXAMPLES
};
typedef struct {
  unsigned draft;
  const char *file, *entry, *name;
  unsigned char data[224];
} ExampleRun;

typedef int (*CheckRun)(const ExampleRun *, const unsigned char *);

void example_run(enum Example id, ExampleRun *run);
int test_records(CheckRun check);

#endif
