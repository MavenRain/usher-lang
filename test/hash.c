/* Known SHA-256 digests across padding, block, chunk and high-bit boundaries. */
#include "store/hash.h"
#include <stdio.h>
#include <string.h>

static int check_mode(const unsigned char *data, size_t len, size_t chunk, const char *want) {
  Digest digest;
  char id[65];
  digest_init(&digest);
  if (!chunk) {
    digest_write(&digest, data, len);
  } else {
    for (size_t pos = 0; pos < len; pos += chunk) {
      size_t step = len - pos < chunk ? len - pos : chunk;
      digest_write(&digest, data + pos, step);
    }
  }
  digest_finish(&digest, id);
  if (strcmp(want, id)) {
    fprintf(stderr, "SHA-256 (len=%zu chunk=%zu): expected %s got %s\n", len, chunk, want, id);
    return 0;
  }
  return 1;
}

static int vector_bytes(const unsigned char *data, size_t len, const char *want) {
  return check_mode(data, len, 0, want) &&
         check_mode(data, len, 1, want) &&
         check_mode(data, len, 7, want);
}

static int vector(const char *text, const char *want) {
  return vector_bytes((const unsigned char *)text, strlen(text), want);
}

int main(void) {
  unsigned char a55[55], a64[64], ff65[65];
  memset(a55, 'a', sizeof a55);
  memset(a64, 'a', sizeof a64);
  memset(ff65, 0xff, sizeof ff65);
  if (!vector("", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") ||
      !vector("abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") ||
      !vector_bytes(a55, sizeof a55,
                    "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318") ||
      !vector("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
              "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") ||
      !vector_bytes(a64, sizeof a64,
                    "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb") ||
      !vector("abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmno"
              "ijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu",
              "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1") ||
      !vector_bytes(ff65, sizeof ff65,
                    "855c9a28fff2bbbd71327165554a00c6fdd44d5d58c1f12b8fdff29b5d67f001"))
    return 1;
  puts("SHA-256: 7 vectors passed");
  return 0;
}
