#ifndef USHER_EXECUTION_PROOF_H
#define USHER_EXECUTION_PROOF_H

#include "proof/circuit.h"

/* Callers retain the statement and proof. Keep the two independent
   40-byte openings and the entire recording private. */
typedef struct {
  unsigned char *data;
  size_t size;
} Proof;

int prove_execution(const Program *p, const unsigned char trace[TRACE_SIZE],
                    unsigned char keys[80], unsigned char statement[STATEMENT_SIZE],
                    Proof *proof);
int verify_execution(const Program *p, const unsigned char statement[STATEMENT_SIZE],
                     const Proof *proof);
int open_record(const Program *p, const unsigned char statement[STATEMENT_SIZE],
                int result, const unsigned char *data, const unsigned char key[40]);
size_t proof_limit(void);
void free_proof(Proof *proof);

#endif
