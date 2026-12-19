/* The two drivers share this checked interface. Only the Wasm writer
   uses the slots as binary type and function indices. */
#ifndef USHER_RUN_LINK_H
#define USHER_RUN_LINK_H

#include "run.h"

enum {
  CURRENT, EVENTS, RUN, POLICY, RANGE, ASCII, OBSERVE, CHOOSE, POINT,
  GATE, DECIDE, SPENT, WROTE, CALLER, FUNCTIONS
};

typedef struct { const IrFunc *fn[FUNCTIONS]; } RunLink;

int link_run(const IrProgram *user, const char *entry, const IrProgram *provider,
             RunLink *link, Diag *diag);

#endif
