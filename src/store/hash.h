#ifndef USHER_STORE_HASH_H
#define USHER_STORE_HASH_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint32_t words[8];
  uint64_t length;
  unsigned char block[64];
} Digest;

void digest_init(Digest *d);
void digest_write(Digest *d, const void *data, size_t size);
void digest_finish(Digest *d, char hex[65]);

#endif
