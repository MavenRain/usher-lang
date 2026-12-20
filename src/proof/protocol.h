#ifndef USHER_EXECUTION_PROTOCOL_H
#define USHER_EXECUTION_PROTOCOL_H

#include "proof/proof.h"
#include "proof/field.h"

#define MIN_LOG 20u
#define FOLDS 4u
#define BLOCK (1u << FOLDS)
#define STAGES 4u
#define QUERIES 1280u
#define TERMINAL 64u
#define HASH_SIZE 48u

typedef struct {
  unsigned char bytes[HASH_SIZE];
} Label;

/* Authentication paths occupy a separate fixed-size suffix.
   Only a prover has a randomness source and writes to the packet. */
typedef struct {
  FILE *random;
  unsigned char *data;
  size_t pos, split, auth, size;
  Label nonce;
  Sponge state;
  uint32_t challenges;
} Transcript;

typedef enum {
  WEIGHT = 1, SUM, BATCH, COMBINE, FOLD, OUTSIDE, SAMPLES, SHIFT
} Challenge;

uint32_t padding(const Circuit *c);
size_t proof_length(uint32_t k, size_t *split);
int coins(FILE *stream, K *out, uint32_t n);
int start_transcript(Transcript *t, const Program *p, uint32_t k,
                     const unsigned char statement[176], FILE *random,
                     const Proof *proof);
int message(Transcript *t, unsigned char *buf, size_t n);
int opening(Transcript *t, unsigned char *buf, size_t n);
int element(Transcript *t, K *a);
K challenge(Transcript *t, Challenge role);
uint32_t queries(uint32_t leaves);
void locations(Transcript *t, uint32_t *indices, uint32_t leaves);

typedef struct {
  Label salt, hash;
} Node;

typedef struct {
  uint32_t stage, leaves;
  Label root;
  Node *nodes;
  K *left, *right;
} Oracle;

void release_tree(Oracle *o);
int commit_tree(Transcript *t, Oracle *o, uint32_t stage,
                const K *left, const K *right, uint32_t n, uint32_t m);
int read_block(Transcript *t, const Oracle *o, uint32_t index, K combine, K values[BLOCK]);

K fold_block(K data[BLOCK], uint32_t x, const K point[FOLDS]);
int shift_weights(K *weight, K *claim, uint32_t n, uint32_t leaves,
                  K u, K outside, const uint32_t *indices, const K *answers, K z);
int whir(Transcript *t, Oracle *o, K *table, K *weights, uint32_t n,
         K claim, K combine);
int argue(Transcript *t, const Circuit *c, uint32_t k);

#endif
