/* Exercise the actual protocol, including a public-only verifier. */
#include "fixtures.h"
#include "proof/protocol.h"
#include <string.h>

static int altered(const Program *p, const unsigned char *pub, Proof *proof, size_t at) {
  if (at >= proof->size) return 0;
  proof->data[at] ^= 1;
  int ok = !verify_execution(p, pub, proof);
  proof->data[at] ^= 1;
  if (!ok) fprintf(stderr, "accepted changed proof byte %zu\n", at);
  return ok;
}

static int damaged(const Program *p, unsigned char pub[176], Proof *proof) {
  static const unsigned fields[] = {0, 32, 80, 128};
  for (unsigned i = 0; i < 4; i++) {
    pub[fields[i]] ^= 1;
    int accepted = verify_execution(p, pub, proof);
    pub[fields[i]] ^= 1;
    if (accepted) return 0;
  }
  Proof bad = *proof;
  bad.size--;
  if (verify_execution(p, pub, &bad)) return 0;
  bad.size += 2;
  if (verify_execution(p, pub, &bad)) return 0;

  /* Header, dimensions, nonce, first root, weight reduction, final
     three values, linear mask and a noncanonical field element. */
  size_t split;
  uint32_t k = proof->data[8];
  if (k != MIN_LOG || proof->size != proof_length(k, &split)) return 0;
  size_t after = 108 + 96*k;
  const size_t main[] = {0, 8, 12, 60, 108, after-1, after, after+32, after+64, after+96};
  for (unsigned i = 0; i < sizeof main / sizeof main[0]; i++)
    if (!altered(p, pub, proof, main[i])) return 0;
  unsigned char saved[4];
  memcpy(saved, proof->data + 108, 4);
  put_le(proof->data + 108, PRIME, 4);
  int rejected = !verify_execution(p, pub, proof);
  memcpy(proof->data + 108, saved, 4);
  if (!rejected) return 0;

  /* Visit all four folds at each stage, the next roots, exterior
     evaluations, sampled values, terminal table and every tree. */
  size_t body = after + 128, path = split;
  for (unsigned j = 0; j < STAGES; j++) {
    for (unsigned i = 0; i < FOLDS; i++, body += 64)
      if (!altered(p, pub, proof, body)) return 0;
    unsigned levels = k + 1 - FOLDS - j*(FOLDS-1);
    uint32_t count = queries(1u << levels);
    if (j + 1 < STAGES) {
      if (!altered(p, pub, proof, body) || !altered(p, pub, proof, body+48) ||
          !altered(p, pub, proof, body+80)) return 0;
      body += 80 + 32*count;
    } else {
      if (!altered(p, pub, proof, body)) return 0;
      body += 32u << (k - STAGES*FOLDS);
    }
    unsigned bytes = BLOCK*(j ? 32u : 64u);
    if (!altered(p, pub, proof, path) || !altered(p, pub, proof, path+bytes) ||
        !altered(p, pub, proof, path+bytes+48) || !altered(p, pub, proof, path+bytes+96))
      return 0;
    path += count*(bytes + 48 + 96*levels);
  }
  return body == split && path == proof->size && altered(p, pub, proof, path-1) &&
         verify_execution(p, pub, proof);
}

static int loose_ends(const Program *p, ExampleRun *r,
                      const unsigned char *pub, unsigned char *keys) {
  for (int role = 0; role < 2; role++) {
    unsigned char *data = r->data + (role ? 216 : 0);
    unsigned char *key = keys + role*40;
    if (!open_record(p, pub, role, data, key)) return 0;
    key[0] ^= 1;
    int wrong = open_record(p, pub, role, data, key);
    key[0] ^= 1;
    if (wrong) return 0;
    data[0] ^= 1;
    wrong = open_record(p, pub, role, data, key);
    data[0] ^= 1;
    if (wrong) return 0;
  }
  return 1;
}

static int independent(const Program *p, const CheckedUnit *u, ExampleRun *r,
                       const unsigned char *pub, const unsigned char *keys, const Proof *proof) {
  Program other;
  Diag d;
  Proof fresh;
  unsigned char message[176], opening[80];
  diag_init(&d);
  if (!select_program(u, "anyDraft", &other, &d) ||
      verify_execution(&other, pub, proof)) return 0;
  if (!prove_execution(p, r->data, opening, message, &fresh)) return 0;
  int ok = verify_execution(p, message, &fresh) && !verify_execution(p, pub, &fresh) &&
           !verify_execution(p, message, proof) && proof->size == fresh.size &&
           !memcmp(message, pub, 80) && memcmp(message+80, pub+80, 48) &&
           memcmp(message+128, pub+128, 48) && memcmp(proof->data+12, fresh.data+12, 48) &&
           memcmp(keys, opening, 40) && memcmp(keys+40, opening+40, 40) &&
           !open_record(p, message, 1, r->data+216, keys+40);
  free_proof(&fresh);
  /* There is no final result if the activated events import is pending. */
  r->data[10] = 0;
  int unexpected = prove_execution(p, r->data, opening, message, &fresh);
  r->data[10] = 2;
  free_proof(&fresh);
  return ok && !unexpected;
}

static int larger_table(void) {
  Diag d;
  CheckedUnit u;
  Program p;
  unsigned char record[224] = {0}, statement[176], keys[80];
  Proof proof = {0};
  record[0] = record[3] = record[22] = 1;
  uint64_t x = UINT64_MAX;
  put_le(record + 24, x, 8);
  for (unsigned i = 0; i < 9; i++) x = x/3 - x/5;
  if (x != UINT64_C(245679178908)) return 0;
  put_le(record + 216, x, 8);
  diag_init(&d);
  int ok = check_unit(&u, "test/execution/large.lang", 0, &d) &&
           select_program(&u, "crushNine", &p, &d) &&
           prove_execution(&p, record, keys, statement, &proof) &&
           proof.size == proof_length(21, NULL) &&
           verify_execution(&p, statement, &proof) &&
           open_record(&p, statement, 1, record+216, keys+40);
  if (d.set) diag_print(&d, stderr);
  printf("large scalar: %zu proof bytes\n", proof.size);
  free_proof(&proof);
  close_unit(&u);
  return ok;
}

int test_arguments(void) {
  if (!larger_table()) return 0;
  size_t length = 0;
  for (int id = 0; id < EXAMPLES; id++) {
    ExampleRun r;
    example_run((enum Example)id, &r);
    Diag d;
    Program p;
    Proof proof = {0};
    CheckedUnit u;
    unsigned char statement[176], keys[80];
    diag_init(&d);
    int ok = check_unit(&u, r.file, (int)r.draft, &d) &&
             select_program(&u, r.entry, &p, &d) &&
             prove_execution(&p, r.data, keys, statement, &proof) &&
             verify_execution(&p, statement, &proof) &&
             loose_ends(&p, &r, statement, keys);
    if (ok && id == RECEIPT) {
      length = proof.size;
      ok = independent(&p, &u, &r, statement, keys, &proof) && damaged(&p, statement, &proof);
    }
    if (id >= RECEIPT && proof.size != length) ok = 0;
    free_proof(&proof);
    close_unit(&u);
    if (!ok) {
      if (d.set) diag_print(&d, stderr);
      fprintf(stderr, "proof check failed on %s\n", r.name);
      return 0;
    }
  }
  printf("arguments: %d fixtures, fresh openings, tampering rejected, draft size %zu\n",
         EXAMPLES, length);
  return 1;
}
