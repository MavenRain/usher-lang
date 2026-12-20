#ifndef USHER_COMPONENT_VALUES_H
#define USHER_COMPONENT_VALUES_H

#include <wasmtime.h>
#include "edges.h"

typedef wasmtime_component_val_t Val;
typedef uint64_t Word;
typedef struct {
  Word target, run, prompt, offset, length, bytes[4];
} Input;
typedef struct {
  Word words[15];
  int audit;
} Report;

void arguments(Val args[2], const Input *in, const Edge *edge);
Val reply(Word raw, int malformed);
int initial_word(const Val *initial, Word *out);
int unpack(const Val *report, Report *out);

#endif
