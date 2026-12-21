#ifndef USHER_GUARD_WIRE_H
#define USHER_GUARD_WIRE_H

#include "guard/guard.h"

#define MOCK_SECONDS 60u

int offer(unsigned cents, int declined, GuardReply *r);
int mock_field(unsigned cents, unsigned serial, char *dst, size_t cap);
int mock_receipt(unsigned serial, GuardReply *r);

#endif
