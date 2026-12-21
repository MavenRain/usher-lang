#ifndef USHER_GUARD_TEST_H
#define USHER_GUARD_TEST_H

#include "guard/guard.h"
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { \
  fprintf(stderr, "guard check failed at %s line %d\n", __FILE__, __LINE__); \
  return 0; \
} } while (0)

extern const char good_report[], refused_report[], terms[], sample_totals[];
extern const char required[], payment[], receipt[], decline[];

int check_discovery(void);

#endif
