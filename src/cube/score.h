#ifndef USHER_CUBE_SCORE_H
#define USHER_CUBE_SCORE_H

#include <stddef.h>
#include <stdint.h>

enum { Q15_LIMIT = 4096, Q15_SCALE = 10000, Q15_CODES = 2 * Q15_SCALE + 1 };

/* Buffers contain exactly the declared number of host-order bit patterns.
   Return zero for a missing input, mismatched size or invalid norm. */
int q15_similarity(const uint16_t *q, size_t nq, const uint16_t *d, size_t nd, int *out);

#endif
