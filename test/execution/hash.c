/* Known answers with SHA3-384 rate boundaries and a multi-block XOF. */
#include "proof/sponge.h"
#include <string.h>

static int matches(const unsigned char *out, size_t n, const char *hex) {
  const char *digits = "0123456789abcdef";
  if (strlen(hex) != n * 2) return 0;
  for (size_t i = 0; i < n; i++)
    if (digits[out[i] >> 4] != hex[i * 2] ||
        digits[out[i] & 15] != hex[i * 2 + 1]) return 0;
  return 1;
}

int test_sponge(void) {
  unsigned char in[311], out[176];
  Sponge s;
  hash_start(&s);
  absorb(&s, "abc", 3);
  hash_finish(&s, out);
  if (!matches(out, 48, "ec01498288516fc926459f58e2c6ad8df9b473cb0fc08c25"
                        "96da7cf0e49be4b298d88cea927ac7f539f1edf228376d25")) return 0;
  memset(in, 'A', 104);
  hash_start(&s);
  absorb(&s, in, 104);
  hash_finish(&s, out);
  if (!matches(out, 48, "9a7bd9e55c44e1c2dc3d38eb87b4cca1caa4994fb658f5f6"
                        "5922f582cb2d00033e5f044a34fe303f2996eda34990620d")) return 0;
  memcpy(in, "Uev0001", 7);
  memset(in + 7, 'p', 48);
  memset(in + 55, 's', 40);
  memset(in + 95, 'r', 8);
  seal_record(1, in + 7, in + 55, in + 95, out);
  if (!matches(out, 48, "c70dfedaa631c408f948883368a593a91cbcb98439954ead"
                        "9ad40e8d7cf2082c47d4cb51baed35fa369265a50205a712")) return 0;
  memset(in + 95, 'e', 216);
  seal_record(0, in + 7, in + 55, in + 95, out);
  if (!matches(out, 48, "753fc48e3dadbf8ef97712ddbe79c192e489afa363f2afc1"
                        "89d1fc5ac8a02791800bff45d742d037600d7ae367ed3529")) return 0;
  xof_start(&s);
  for (size_t i = 0; i < sizeof in; i++) absorb(&s, in + i, 1);
  xof_finish(&s, out, sizeof out);
  return matches(out, sizeof out,
    "e4c8ad8ff314c73d7e000616803d214ee17aa49c3eea63b5b378451598692f5f"
    "be99fe64256ee070f08b29104fc85e8d6a5af7c9e07c3b8ed28f525dca9dc321"
    "db9bae2902852bcaf9531179194714ca545bf1c1c711a928433bba286e586c919"
    "fdd0f5edf2f1d699a1976617d40764c760dee25efeb3a45c01bbe77468b838bb"
    "132117f68823eabe366c7c4696ec97d5cb2565de220871352c4f4d3102bc6dfce"
    "d0130d296334318a8c9a5db2dba42e");
}
