/* Offline reproduction for the nine ASCII samples in docs/TOKENS.md.
   Refuse a different rank table or text outside the measured subset. */
#include "store/hash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RANKS 100256u
#define TABLE_BYTES 1681126u
#define TABLE_SHA "223921b76ee99bde995b7ff738513eef100fb51d18c93597a113bcffe865b2a7"
#define MAX_PIECE 128u

typedef struct {
  const char *key;
  unsigned id;
} Rank;

static Rank table[RANKS];

static size_t load(const char *path, char *bytes, size_t cap, char sha[65]) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  size_t n = fread(bytes, 1, cap, f);
  int ok = n && n < cap && !ferror(f);
  if (fclose(f) || !ok) return 0;
  bytes[n] = 0;
  Digest d;
  digest_init(&d);
  digest_write(&d, bytes, n);
  digest_finish(&d, sha);
  return n;
}

static int order(const void *a, const void *b) {
  const Rank *x = a, *y = b;
  return strcmp(x->key, y->key);
}

static int ranks(const char *path) {
  static char bytes[TABLE_BYTES + 1];
  char sha[65], *p = bytes;
  if (load(path, bytes, sizeof bytes, sha) != TABLE_BYTES || strcmp(sha, TABLE_SHA)) return 0;
  for (unsigned i = 0; i < RANKS; i++) {
    char *space = strchr(p, ' '), *end;
    if (!space || strtoul(space + 1, &end, 10) != i || *end != '\n') return 0;
    *space = 0;
    table[i] = (Rank){p, i};
    p = end + 1;
  }
  if (*p) return 0;
  qsort(table, RANKS, sizeof *table, order);
  return 1;
}

/* Look up each possible merge in the original base64 vocabulary. */
static unsigned rank_of(const char *s, size_t n) {
  static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  char key[4 * ((MAX_PIECE + 2) / 3) + 1];
  if (!n || n > MAX_PIECE) return RANKS;
  size_t j = 0;
  for (size_t i = 0; i < n; i += 3) {
    unsigned x = (unsigned char)s[i];
    unsigned y = i + 1 < n ? (unsigned char)s[i+1] : 0;
    unsigned z = i + 2 < n ? (unsigned char)s[i+2] : 0;
    key[j++] = b64[x >> 2];
    key[j++] = b64[((x & 3) << 4) | (y >> 4)];
    key[j++] = i + 1 < n ? b64[((y & 15) << 2) | (z >> 6)] : '=';
    key[j++] = i + 2 < n ? b64[z & 63] : '=';
  }
  key[j] = 0;
  Rank query = {key, 0};
  const Rank *found = bsearch(&query, table, RANKS, sizeof *table, order);
  return found ? found->id : RANKS;
}

static int letter(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static int digit(char c) {
  return c >= '0' && c <= '9';
}

static int punctuation(char c) {
  return c > ' ' && !letter(c) && !digit(c);
}

/* cl100k_base split on printable ASCII without apostrophes, plus LF.
   Only a single leading non-digit can attach to a word. */
static size_t piece(const char *s) {
  size_t n = 0;
  if (letter(*s) || (*s != '\n' && !digit(*s) && letter(s[1]))) {
    n = 1;
    while (letter(s[n])) n++;
  } else if (digit(*s)) {
    while (n < 3 && digit(s[n])) n++;
  } else if (punctuation(*s) || (*s == ' ' && punctuation(s[1]))) {
    n = 1;
    while (punctuation(s[n])) n++;
    while (s[n] == '\n') n++;
  } else {
    size_t last_lf = 0;
    while (s[n] == ' ' || s[n] == '\n') {
      if (s[n++] == '\n') last_lf = n;
    }
    if (s[n] && last_lf) return last_lf;
    if (s[n] && n > 1) n--;
  }
  return n;
}

/* Start with one token per byte. Repeatedly merge the leftmost pair
   of least rank. Record every ID as decimal digits followed by LF. */
static int encode(const char *s, size_t n, Digest *ids, size_t *count) {
  size_t offset[MAX_PIECE + 1];
  if (!n || n > MAX_PIECE) return 0;
  for (size_t i = 0; i <= n; i++) offset[i] = i;
  if (rank_of(s, n) < RANKS) {
    offset[1] = n;
    n = 1;
  }
  while (n > 1) {
    unsigned best = RANKS;
    size_t cut = 0;
    for (size_t i = 0; i + 1 < n; i++) {
      unsigned r = rank_of(s + offset[i], offset[i+2] - offset[i]);
      if (r < best) {
        best = r;
        cut = i + 1;
      }
    }
    if (best == RANKS) break;
    memmove(offset + cut, offset + cut + 1, (n - cut) * sizeof *offset);
    n--;
  }
  for (size_t i = 0; i < n; i++) {
    char line[16];
    unsigned id = rank_of(s + offset[i], offset[i+1] - offset[i]);
    int used = snprintf(line, sizeof line, "%u\n", id);
    if (id >= RANKS || used <= 0 || (size_t)used >= sizeof line) return 0;
    digest_write(ids, line, (size_t)used);
  }
  *count += n;
  return 1;
}

static int sample(const char *path, FILE *manifest) {
  char bytes[8193], sha[65], encoded[65];
  size_t n = load(path, bytes, sizeof bytes, sha);
  if (!n || bytes[n-1] != '\n') return 0;
  for (size_t i = 0; i < n; i++)
    if (bytes[i] != '\n' && (bytes[i] < ' ' || bytes[i] > '~' || bytes[i] == '\'')) return 0;
  if (manifest) {
    char line[512], prefix[160];
    int used = snprintf(prefix, sizeof prefix, "%s\t%zu\t", path, n);
    if (used <= 0 || (size_t)used >= sizeof prefix || !fgets(line, sizeof line, manifest) ||
        strncmp(line, prefix, (size_t)used)) return 0;
    const char *p = line + used;
    if (*p < '1' || *p > '9') return 0;
    size_t tok = 0;
    while (digit(*p)) {
      tok = tok * 10 + (size_t)(*p++ - '0');
      if (tok > n) return 0;
    }
    if (*p++ != '\t' || strncmp(p, sha, 64) || p[64] != '\t') return 0;
    p += 65;
    for (size_t i = 0; i < 64; i++)
      if (!((p[i] >= '0' && p[i] <= '9') || (p[i] >= 'a' && p[i] <= 'f'))) return 0;
    return p[64] == '\n' && p[65] == '\0';
  }
  Digest ids;
  size_t count = 0;
  digest_init(&ids);
  for (size_t at = 0; at < n;) {
    size_t len = piece(bytes + at);
    if (!encode(bytes + at, len, &ids, &count)) return 0;
    at += len;
  }
  digest_finish(&ids, encoded);
  return printf("%s\t%zu\t%zu\t%s\t%s\n", path, n, count, sha, encoded) > 0;
}

int main(int argc, char **argv) {
  static const char *files[] = {
    "examples/skill/1-limit.lang", "docs/tokens/limit-python.txt", "docs/tokens/limit-rust.txt",
    "examples/skill/2-append.lang", "docs/tokens/append-python.txt", "docs/tokens/append-rust.txt",
    "examples/skill/3-slot.lang", "docs/tokens/slot-python.txt", "docs/tokens/slot-rust.txt"
  };
  const char *header = "file\tbytes\ttokens\tsha256\tids_sha256\n";
  FILE *manifest = NULL;
  int ok;
  if (argc == 1) {
    char line[128];
    manifest = fopen("docs/tokens/counts.tsv", "rb");
    if (!manifest) return 2;
    ok = fgets(line, sizeof line, manifest) && !strcmp(header, line);
  } else {
    if (argc != 2 || !ranks(argv[1]) || rank_of("hello", 5) != 15339 || rank_of(" world", 6) != 1917) {
      fputs("Supply the local cl100k_base.tiktoken file pinned in docs/TOKENS.md\n", stderr);
      return 2;
    }
    ok = fputs(header, stdout) >= 0;
  }
  for (size_t i = 0; ok && i < sizeof files / sizeof files[0]; i++) {
    ok = sample(files[i], manifest);
    if (!ok) fprintf(stderr, "Check token input %s\n", files[i]);
  }
  if (manifest) {
    if (getc(manifest) != EOF || ferror(manifest)) ok = 0;
    if (fclose(manifest)) ok = 0;
    if (ok) puts("tokens: 9 sample sizes and source digests checked");
  }
  return !ok || fflush(stdout) || ferror(stdout);
}
