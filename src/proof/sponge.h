#ifndef USHER_PROOF_SPONGE_H
#define USHER_PROOF_SPONGE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
  uint64_t a[25];
  unsigned rate, pos;
} Sponge;

extern const unsigned keccak_rho[25];
extern const uint64_t keccak_rc[24];

uint64_t word_le(const unsigned char *bytes);
void put_le(unsigned char *bytes, uint64_t n, unsigned count);
void hash_start(Sponge *s);
void xof_start(Sponge *s);
void absorb(Sponge *s, const void *data, size_t n);
void absorb_u32(Sponge *s, uint32_t value);
void hash_finish(Sponge *s, unsigned char out[48]);
void xof_finish(Sponge *s, unsigned char *out, size_t n);
void seal_record(int result, const unsigned char program[48],
                 const unsigned char blind[40], const unsigned char *data,
                 unsigned char digest[48]);

#endif
