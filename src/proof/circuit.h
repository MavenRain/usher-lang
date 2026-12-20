#ifndef USHER_PROOF_CIRCUIT_H
#define USHER_PROOF_CIRCUIT_H

#include "proof/program.h"

#define PRIME UINT32_C(2013265921)
#define MAX_LOG 22u
#define MAX_SIZE (1u << MAX_LOG)
#define TRACE_SIZE 224u
#define EVIDENCE_SIZE 216u
#define STATEMENT_SIZE 176u

/* Each row has three consecutive linear forms A, B and C, with
   A * B = C. Slot zero in a form means the constant one. */
typedef struct {
  uint32_t slot;
  int32_t factor;
} Coefficient;
typedef struct {
  uint32_t rows, variables, terms;
  uint32_t *end, *values;
  Coefficient *matrix;
  uint32_t form, end_cap, value_cap, term_cap;
  int failed;
} Circuit;

/* A wire is a literal. The low bit takes its Boolean complement.
   Literals 0 and 1 are constants. Auxiliary products use even
   literals and never pass through Boolean operations. */
typedef uint32_t Wire;
typedef struct { Wire bit[64]; } Word;
typedef struct { Word header[24], word[25]; } Recording;

void circuit_free(Circuit *c);
int circuit_satisfied(const Circuit *c);
void circuit_values(const Circuit *c, uint32_t row, uint32_t out[3]);
Wire variable(Circuit *c, uint32_t value);
void coefficient(Circuit *c, Wire w, int32_t k);
void end_form(Circuit *c);
void set_equal(Circuit *c, Wire a, Wire b);
Wire input_bit(Circuit *c, unsigned value);
Wire both(Circuit *c, Wire a, Wire b);
Wire parity(Circuit *c, Wire a, Wire b);
Wire either_bit(Circuit *c, Wire a, Wire b);
Wire mux(Circuit *c, Wire test, Wire a, Wire b);
uint32_t assigned(const Circuit *c, Wire w);

Word literal(uint64_t n);
Word read_bits(Circuit *c, const unsigned char *bytes, unsigned count);
Word field_bits(Word x, unsigned start, unsigned count);
Word boolean(Wire w);
Wire nonzero(Circuit *c, Word x);
Wire equal_word(Circuit *c, Word a, Word b);
Wire at_most(Circuit *c, Word a, Word b);
Word choose_word(Circuit *c, Wire test, Word a, Word b);
void same_word(Circuit *c, Word a, Word b);
Word operation(Circuit *c, IrOp op, Word x, Word y);
Word invoke(Circuit *c, const IrFunc *f, const Word *args);

void seal_constraints(Circuit *c, int result, const unsigned char *id,
                      const unsigned char *blind, const Recording *r,
                      const unsigned char *digest);
int machine_constraints(Circuit *c, const Program *p, Recording *r,
                        const unsigned char *trace);
int proof_constraints(Circuit *c, const Program *p, const unsigned char *trace,
                      const unsigned char *keys, const unsigned char *statement);

#endif
