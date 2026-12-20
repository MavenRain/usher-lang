/* Keccak-f[1600]. Words in a sponge block are little-endian, x first. */
#include "proof/sponge.h"
#include <string.h>

const unsigned keccak_rho[25] = {
   0,  1, 62, 28, 27, 36, 44,  6, 55, 20, 3, 10, 43,
  25, 39, 41, 45, 15, 21,  8, 18,  2, 61, 56, 14
};

const uint64_t keccak_rc[24] = {
  0x0000000000000001, 0x0000000000008082, 0x800000000000808a,
  0x8000000080008000, 0x000000000000808b, 0x0000000080000001,
  0x8000000080008081, 0x8000000000008009, 0x000000000000008a,
  0x0000000000000088, 0x0000000080008009, 0x000000008000000a,
  0x000000008000808b, 0x800000000000008b, 0x8000000000008089,
  0x8000000000008003, 0x8000000000008002, 0x8000000000000080,
  0x000000000000800a, 0x800000008000000a, 0x8000000080008081,
  0x8000000000008080, 0x0000000080000001, 0x8000000080008008
};

static uint64_t rot(uint64_t x, unsigned r) {
  return r ? (x << r) | (x >> (64 - r)) : x;
}

static void keccak(uint64_t *a) {
  uint64_t c[5], b[25];
  for (unsigned r = 0; r < 24; r++) {
    for (unsigned x = 0; x < 5; x++)
      c[x] = a[x] ^ a[5+x] ^ a[10+x] ^ a[15+x] ^ a[20+x];
    for (unsigned x = 0; x < 5; x++) {
      uint64_t d = c[(x + 4) % 5] ^ rot(c[(x + 1) % 5], 1);
      for (unsigned y = 0; y < 5; y++) {
        unsigned j = x + 5*y;
        b[y + 5*((2*x + 3*y) % 5)] = rot(a[j] ^ d, keccak_rho[j]);
      }
    }
    for (unsigned j = 0; j < 25; j += 5)
      for (unsigned x = 0; x < 5; x++)
        a[j+x] = b[j+x] ^ (~b[j+(x+1)%5] & b[j+(x+2)%5]);
    a[0] ^= keccak_rc[r];
  }
}

uint64_t word_le(const unsigned char *bytes) {
  uint64_t n = 0;
  for (unsigned i = 0; i < 8; i++) n |= (uint64_t)bytes[i] << (8*i);
  return n;
}

void put_le(unsigned char *bytes, uint64_t n, unsigned count) {
  for (unsigned i = 0; i < count; i++) {
    bytes[i] = (unsigned char)n;
    n >>= 8;
  }
}

void hash_start(Sponge *s) {
  memset(s, 0, sizeof *s);
  s->rate = 104;
}

void xof_start(Sponge *s) {
  hash_start(s);
  s->rate = 136;
}

void absorb(Sponge *s, const void *data, size_t n) {
  const unsigned char *p = data;
  while (n) {
    if (!(s->pos % 8) && n >= 8) {
      s->a[s->pos / 8] ^= word_le(p);
      s->pos += 8;
      p += 8;
      n -= 8;
    } else {
      s->a[s->pos / 8] ^= (uint64_t)*p++ << (8*(s->pos % 8));
      s->pos++;
      n--;
    }
    if (s->pos == s->rate) {
      keccak(s->a);
      s->pos = 0;
    }
  }
}

void absorb_u32(Sponge *s, uint32_t value) {
  unsigned char bytes[4];
  put_le(bytes, value, 4);
  absorb(s, bytes, sizeof bytes);
}

static void finish(Sponge *s, unsigned tag, unsigned char *out, size_t n) {
  s->a[s->pos / 8] ^= (uint64_t)tag << (8*(s->pos % 8));
  s->a[s->rate / 8 - 1] ^= UINT64_C(1) << 63;
  while (n) {
    size_t take = n < s->rate ? n : s->rate;
    keccak(s->a);
    for (size_t i = 0; i < take; i++)
      *out++ = (unsigned char)(s->a[i / 8] >> (8*(i % 8)));
    n -= take;
  }
}

void hash_finish(Sponge *s, unsigned char out[48]) {
  finish(s, 6, out, 48);
}

void xof_finish(Sponge *s, unsigned char *out, size_t n) {
  finish(s, 31, out, n);
}

void seal_record(int result, const unsigned char program[48],
                 const unsigned char blind[40], const unsigned char *data,
                 unsigned char digest[48]) {
  Sponge s;
  hash_start(&s);
  absorb(&s, result ? "Urs0001" : "Uev0001", 7);
  absorb(&s, program, 48);
  absorb(&s, blind, 40);
  absorb(&s, data, result ? 8 : 216);
  hash_finish(&s, digest);
}
