/* Override one field of test/run/draft.txt. The typed host takes
   "value". The independent core controls take "core" instead.
   The last five columns specify the complete decision. */
#include <stdint.h>

enum Field { PROVIDER, ENDPOINT, INCARNATION, RUN_PIN, PROMPT_PIN,
             BAD_CURRENT, BAD_EVENTS, OFFSET };

typedef struct {
  enum Field field;
  uint64_t value, core;
  unsigned result, calls, issued, gate, wrote;
} Edge;

#define TAG (UINT64_C(1) << 63)
static const Edge edges[] = {
  {PROVIDER, 257, 16777216, 6, 0, 0, 0, 0},
  {ENDPOINT, 258, 16777216, 6, 0, 0, 0, 0},
  {INCARNATION, 259, 16777216, 6, 0, 0, 0, 0},
  {PROVIDER, UINT64_MAX, 16777216, 6, 0, 0, 0, 0},
  {ENDPOINT, TAG + 2, 16777216, 6, 0, 0, 0, 0},
  {INCARNATION, TAG + 3, 16777216, 6, 0, 0, 0, 0},
  {RUN_PIN, 0, 256, 6, 0, 0, 0, 0},
  {PROMPT_PIN, 0, 256, 6, 0, 0, 0, 0},
  {RUN_PIN, 5, 5, 8, 2, 1, 1, 1},
  {PROMPT_PIN, 1, 1, 6, 1, 1, 0, 0},
  {BAD_CURRENT, UINT64_C(432347763334906369), TAG, 6, 1, 0, 0, 0},
  {BAD_CURRENT, TAG + 1, TAG, 6, 1, 0, 0, 0},
  {BAD_CURRENT, TAG + 7, TAG, 6, 1, 0, 0, 0},
  {BAD_CURRENT, TAG + 8, TAG + 8, 6, 1, 0, 0, 0},
  {BAD_EVENTS, UINT64_C(2738190772548600321), TAG, 6, 2, 1, 0, 0},
  {BAD_EVENTS, TAG + 1, TAG, 6, 2, 1, 0, 0},
  {BAD_EVENTS, TAG + 7, TAG, 6, 2, 1, 0, 0},
  {BAD_EVENTS, TAG + 8, TAG + 8, 6, 2, 1, 0, 0},
  {OFFSET, 119, 119, 8, 2, 1, 1, 1},
  {OFFSET, 127, 127, 8, 2, 1, 1, 1},
  {OFFSET, 129, 129, 8, 2, 1, 1, 1},
  {OFFSET, 159, 159, 8, 2, 1, 1, 1},
  {OFFSET, 255, 255, 8, 2, 1, 1, 1},
  {OFFSET, 256, 256, 8, 2, 1, 1, 1}
};
#undef TAG
#define EDGE_COUNT (sizeof edges / sizeof edges[0])
