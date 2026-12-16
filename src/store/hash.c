/* SHA-256. All word arithmetic is unsigned modulo 2^32. */
#include "store/hash.h"
#include <string.h>

static const uint32_t round_word[64] = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
};

static uint32_t rotate(uint32_t x, unsigned shift) {
  return (x >> shift) | (x << (32 - shift));
}

static void compress(Digest *d) {
  uint32_t w[64], *v = d->words;
  uint32_t a = v[0], b = v[1], c = v[2], h = v[7];
  uint32_t e = v[4], f = v[5], g = v[6], fourth = v[3];
  for (unsigned i = 0; i < 16; i++) {
    const unsigned char *p = d->block + 4 * i;
    w[i] = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
  }
  for (unsigned i = 16; i < 64; i++) {
    uint32_t x = w[i - 15], y = w[i - 2];
    uint32_t s = rotate(x, 7) ^ rotate(x, 18) ^ (x >> 3);
    uint32_t t = rotate(y, 17) ^ rotate(y, 19) ^ (y >> 10);
    w[i] = w[i - 16] + s + w[i - 7] + t;
  }
  for (unsigned i = 0; i < 64; i++) {
    uint32_t s = rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25);
    uint32_t t = rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22);
    uint32_t u = h + s + ((e & f) ^ (~e & g)) + round_word[i] + w[i];
    uint32_t z = t + ((a & b) ^ (a & c) ^ (b & c));
    h = g; g = f; f = e; e = fourth + u;
    fourth = c; c = b; b = a; a = u + z;
  }
  v[0] += a; v[1] += b; v[2] += c; v[3] += fourth;
  v[4] += e; v[5] += f; v[6] += g; v[7] += h;
}

void digest_init(Digest *d) {
  static const uint32_t initial[8] = {
    0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19
  };
  memcpy(d->words, initial, sizeof initial);
  d->length = 0;
}

void digest_write(Digest *d, const void *data, size_t size) {
  const unsigned char *p = data;
  while (size) {
    size_t pos = (size_t)(d->length % 64), n = 64 - pos;
    if (n > size) n = size;
    memcpy(d->block + pos, p, n);
    d->length += n;
    p += n;
    size -= n;
    if (pos + n == 64) compress(d);
  }
}

void digest_finish(Digest *d, char hex[65]) {
  static const unsigned char pad[64] = {128};
  static const char digits[] = "0123456789abcdef";
  unsigned char length[8];
  uint64_t bits = d->length * 8;
  size_t pos = (size_t)(d->length % 64);
  for (unsigned i = 0; i < 8; i++) length[7 - i] = (unsigned char)(bits >> (8 * i));
  digest_write(d, pad, (pos < 56 ? 56 : 120) - pos);
  digest_write(d, length, 8);
  for (unsigned i = 0; i < 64; i++)
    hex[i] = digits[(d->words[i / 8] >> (28 - 4 * (i % 8))) & 15];
  hex[64] = 0;
}
