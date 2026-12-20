/* Bit constraints for SHA3-384, including both private blinds. */
#include "proof/circuit.h"
#include "proof/sponge.h"
#include <string.h>

typedef Wire Lane[64];

static void permutation(Circuit *c, Lane *a) {
  Lane b[25], column[5], d[5];
  for (unsigned round = 0; round < 24; round++) {
    for (unsigned x = 0; x < 5; x++)
      for (unsigned i = 0; i < 64; i++) {
        Wire v = a[x][i];
        for (unsigned y = 1; y < 5; y++) v = parity(c, v, a[x+5*y][i]);
        column[x][i] = v;
      }
    for (unsigned x = 0; x < 5; x++)
      for (unsigned i = 0; i < 64; i++)
        d[x][i] = parity(c, column[(x+4)%5][i], column[(x+1)%5][(i+63)%64]);
    for (unsigned j = 0; j < 25; j++) {
      unsigned x = j%5, y = j/5, to = y + 5*((2*x + 3*y)%5);
      for (unsigned i = 0; i < 64; i++)
        b[to][(i + keccak_rho[j])%64] = parity(c, a[j][i], d[x][i]);
    }
    for (unsigned j = 0; j < 25; j += 5)
      for (unsigned x = 0; x < 5; x++)
        for (unsigned i = 0; i < 64; i++) {
          Wire t = both(c, b[j+(x+1)%5][i] ^ 1u, b[j+(x+2)%5][i]);
          a[j+x][i] = parity(c, b[j+x][i], t);
        }
    for (unsigned i = 0; i < 64; i++) a[0][i] ^= (Wire)((keccak_rc[round] >> i) & 1);
  }
}

static Wire bit(const unsigned char *x, unsigned i) {
  return ((unsigned)x[i/8] >> (i%8)) & 1u;
}

void seal_constraints(Circuit *c, int result, const unsigned char *id,
                      const unsigned char *blind, const Recording *r,
                      const unsigned char *digest) {
  const unsigned char *tag = (const unsigned char *)(result ? "Urs0001" : "Uev0001");
  Lane a[25] = {{0}};
  Wire msg[3*832];
  unsigned n = 0;
  for (unsigned i = 0; i < 7*8; i++) msg[n++] = bit(tag, i);
  for (unsigned i = 0; i < 48*8; i++) msg[n++] = bit(id, i);
  for (unsigned i = 0; i < 40*8; i++)
    msg[n++] = input_bit(c, blind ? bit(blind, i) : 0);
  if (result) {
    for (unsigned i = 0; i < 64; i++) msg[n++] = r->word[24].bit[i];
  } else {
    for (unsigned j = 0; j < 24; j++)
      for (unsigned i = 0; i < 8; i++) msg[n++] = r->header[j].bit[i];
    for (unsigned j = 0; j < 24; j++)
      for (unsigned i = 0; i < 64; i++) msg[n++] = r->word[j].bit[i];
  }
  /* Exactly one byte remains in the final rate block in both domains. */
  for (unsigned i = 0; i < 8; i++) msg[n++] = (0x86u >> i) & 1u;
  for (unsigned j = 0; j < n; j += 832) {
    for (unsigned i = 0; i < 832; i++)
      a[i/64][i%64] = parity(c, a[i/64][i%64], msg[j+i]);
    permutation(c, a);
  }
  for (unsigned i = 0; i < 384; i++)
    set_equal(c, a[i/64][i%64], bit(digest, i));
}

int proof_constraints(Circuit *c, const Program *p, const unsigned char *trace,
                      const unsigned char *keys, const unsigned char *statement) {
  Recording r;
  if (memcmp(p->id, statement, 80) || !machine_constraints(c, p, &r, trace)) return 0;
  seal_constraints(c, 0, p->id + 32, keys, &r, statement + 80);
  seal_constraints(c, 1, p->id + 32, keys ? keys + 40 : NULL, &r, statement + 128);
  return !c->failed && c->form == 3*c->rows;
}
