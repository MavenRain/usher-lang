/* Private stand-in for wasm-tools. Pass through the real template
   until the chosen stage, then fail or supply an invalid header. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
  const char *stop = getenv("USHER_TEST_STEP");
  if (!stop || argc < 2) return 2;
  if (!strcmp(stop, argv[1])) return 1;
  if (strcmp(argv[1], "parse")) return 0;
  if (argc != 5 || strcmp(argv[3], "-o")) return 2;
  FILE *out = fopen(argv[4], "wb");
  FILE *in = fopen("build/check/component/template.wasm", "rb");
  int ok = out && in;
  if (ok && !strcmp(stop, "header")) ok = fputc(1, out) != EOF;
  int c;
  while (ok && (c = fgetc(in)) != EOF) ok = fputc(c, out) != EOF;
  if (in && ferror(in)) ok = 0;
  if (in && fclose(in)) ok = 0;
  if (out && fclose(out)) ok = 0;
  return !ok;
}
