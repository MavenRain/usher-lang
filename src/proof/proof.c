#include "proof/protocol.h"
#include <stdlib.h>
#include <string.h>

int open_record(const Program *p, const unsigned char statement[176],
                int result, const unsigned char *data, const unsigned char key[40]) {
  unsigned char digest[48];
  if (memcmp(statement, p->id, 80)) return 0;
  seal_record(result, statement + 32, key, data, digest);
  return !memcmp(statement + (result ? 128 : 80), digest, 48);
}

void free_proof(Proof *proof) {
  free(proof->data);
  proof->data = NULL;
  proof->size = 0;
}

static int protocol(const Program *p, const unsigned char statement[176],
                    FILE *source, const Proof *proof, const Circuit *c, uint32_t k) {
  Transcript t;
  return start_transcript(&t, p, k, statement, source, proof) &&
         argue(&t, c, k) && t.pos == t.split && t.auth == t.size;
}

int prove_execution(const Program *p, const unsigned char trace[224],
                    unsigned char keys[80], unsigned char statement[176],
                    Proof *proof) {
  Circuit c = {0};
  int ok = 0;
  proof->data = NULL;
  proof->size = 0;
  FILE *source = fopen("/dev/urandom", "rb");
  if (!source) return 0;
  if (fread(keys, 80, 1, source) == 1) {
    memcpy(statement, p->id, 80);
    seal_record(0, p->id + 32, keys, trace, statement + 80);
    seal_record(1, p->id + 32, keys + 40, trace + 216, statement + 128);
    if (proof_constraints(&c, p, trace, keys, statement) && circuit_satisfied(&c)) {
      uint32_t k = padding(&c);
      proof->size = proof_length(k, NULL);
      if (proof->size) proof->data = malloc(proof->size);
      if (proof->data) ok = protocol(p, statement, source, proof, &c, k);
    }
  }
  if (fclose(source)) ok = 0;
  circuit_free(&c);
  if (!ok) free_proof(proof);
  return ok;
}

int verify_execution(const Program *p, const unsigned char statement[176],
                     const Proof *proof) {
  Circuit c = {0};
  if (!proof->data || proof->size < proof_length(MIN_LOG, NULL) ||
      proof->size > proof_limit()) return 0;
  int ok = proof_constraints(&c, p, NULL, NULL, statement) &&
           protocol(p, statement, NULL, proof, &c, padding(&c));
  circuit_free(&c);
  return ok;
}
