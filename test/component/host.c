/* Controlled, synchronous Wasmtime host. One fresh store per row.
   No WASI services, files, network, desktop or real input imports. */
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "values.h"

typedef struct {
  wasm_engine_t *engine;
  wasmtime_component_t *component;
  wasmtime_component_export_index_t *entry;
} Program;

typedef struct {
  wasmtime_context_t *context;
  wasmtime_component_func_t run;
  Input input;
  const Edge *edge;
  Word replies[2], initial, nested[2];
  unsigned calls;
  int busy, finished, prefixes;
} Session;

typedef struct { Session *session; unsigned slot; } Reader;

static int checked(wasmtime_error_t *error) {
  if (!error) return 1;
  wasm_name_t message;
  wasmtime_error_message(error, &message);
  fwrite(message.data, 1, message.size, stderr);
  fputc('\n', stderr);
  wasm_name_delete(&message);
  wasmtime_error_delete(error);
  return 0;
}

/* Synchronous canonical calls cannot reenter the same component.
   Refuse in the embedding before borrowing its context again. A
   repeat after return must reach the actual exported function. */
static int invoke(Session *s, Report *report) {
  if (s->busy) {
    report->words[0] = 6;
    report->audit = 0;
    return 1;
  }
  /* Give the C API a valid empty slot with no owned children. */
  Val args[2], result = {.kind = WASMTIME_COMPONENT_BOOL};
  arguments(args, &s->input, s->edge);
  s->busy = 1;
  int ok = checked(wasmtime_component_func_call(&s->run, s->context, args, 2, &result, 1));
  s->busy = 0;
  wasmtime_component_val_delete(&args[0]);
  wasmtime_component_val_delete(&args[1]);
  if (!ok) return 0;
  ok = unpack(&result, report);
  wasmtime_component_val_delete(&result);
  return ok;
}

static wasmtime_error_t *read_import(void *data, wasmtime_context_t *context,
    const wasmtime_component_func_type_t *type, Val *args, size_t count, Val *results, size_t n) {
  (void)context;
  (void)type;
  Reader *reader = data;
  Session *s = reader->session;
  unsigned i = reader->slot;
  if (!s->busy || s->finished || s->calls != i || count != i || n != 1)
    return wasmtime_error_new("unexpected read or order");
  if (i && (!initial_word(args, &s->initial) || s->initial != s->replies[0]))
    return wasmtime_error_new("events did not receive the exact observation");
  s->calls++;
  /* Discard the caller's source buffer. Never write into a borrowed
     component value. Try a nested request with no answer available. */
  memset(&s->input, 0xcc, sizeof s->input);
  Report nested = {0};
  if (!invoke(s, &nested) || nested.audit || nested.words[0] != 6 || s->calls != i + 1)
    return wasmtime_error_new("reentry changed the pending call");
  s->nested[i] = nested.words[0];
  if (s->prefixes) {
    printf("pending %s, reads %u, nested %" PRIu64 "\n", i ? "events" : "current", s->calls, s->nested[i]);
    if (fflush(stdout)) return wasmtime_error_new("cannot save prefix");
  }
  int bad = s->edge && s->edge->field == (i ? BAD_EVENTS : BAD_CURRENT);
  results[0] = reply(bad ? s->edge->value : s->replies[i], bad);
  return NULL;
}

static int prepare(Session *s, char *p) {
  static const char digits[] = "0123456789abcdef";
  Word *values[] = {&s->input.target, &s->input.run, &s->input.prompt, &s->input.offset,
                    &s->input.length, &s->replies[0], &s->replies[1]};
  for (unsigned i = 0; i < 7; i++) {
    if (*p < '0' || *p > '9') return 0;
    char *end;
    errno = 0;
    uintmax_t value = strtoumax(p, &end, 10);
    if (errno || value > UINT64_MAX || *end != ' ') return 0;
    *values[i] = (Word)value;
    p = end + 1;
  }
  if (strlen(p) != 65 || p[64] != '\n') return 0;
  for (unsigned i = 0; i < 32; i++) {
    const char *hi = strchr(digits, p[2 * i]), *lo = strchr(digits, p[2 * i + 1]);
    if (!hi || !lo) return 0;
    Word byte = (Word)((hi - digits) * 16 + (lo - digits));
    s->input.bytes[i / 8] |= byte << (8 * (i % 8));
  }
  return 1;
}

static int exercise(Session *s, const char *row) {
  Report first = {0}, repeat = {0};
  if (!invoke(s, &first)) return 0;
  if (!first.audit) {
    fprintf(stderr, "input %sexpected first journal, got none\n", row);
    return 0;
  }
  s->finished = 1;
  s->input = (Input){0};
  s->edge = NULL;
  if (!invoke(s, &repeat)) return 0;
  if (repeat.audit || repeat.words[0] != 6) {
    fprintf(stderr, "input %sexpected repeat 6 without journal, got %" PRIu64 " %s journal\n",
            row, repeat.words[0], repeat.audit ? "with" : "without");
    return 0;
  }
  printf("%" PRIu64 " %" PRIu64 " 0 ", first.words[0], repeat.words[0]);
  for (unsigned i = 0; i < 15; i++)
    for (unsigned j = 0; j < 8; j++)
      printf("%02x", (unsigned)((first.words[i] >> (8 * j)) & 255));
  if (s->calls > 0) printf(" c:%" PRIu64, s->nested[0]);
  if (s->calls > 1) printf(" e:%" PRIu64 ":%" PRIu64, s->initial, s->nested[1]);
  putchar('\n');
  return !ferror(stdout) && !fflush(stdout);
}

static int row(Program *p, char *line, const Edge *edge, int prefixes, int omit) {
  Session s = {0};
  s.edge = edge;
  s.prefixes = prefixes;
  if (!prepare(&s, line)) return 0;
  Reader readers[] = {{&s, 0}, {&s, 1}};
  wasmtime_store_t *store = wasmtime_store_new(p->engine, NULL, NULL);
  if (!store) return 0;
  s.context = wasmtime_store_context(store);
  wasmtime_component_linker_t *linker = wasmtime_component_linker_new(p->engine);
  wasmtime_component_linker_instance_t *root = linker ? wasmtime_component_linker_root(linker) : NULL;
  int ok = root && checked(wasmtime_component_linker_instance_add_func(
    root, "current", 7, read_import, &readers[0], NULL));
  if (ok && !omit) ok = checked(wasmtime_component_linker_instance_add_func(
    root, "events", 6, read_import, &readers[1], NULL));
  if (root) wasmtime_component_linker_instance_delete(root);
  wasmtime_component_instance_t instance;
  if (ok) ok = checked(wasmtime_component_linker_instantiate(linker, s.context, p->component, &instance)) &&
               wasmtime_component_instance_get_func(&instance, s.context, p->entry, &s.run) &&
               exercise(&s, line);
  if (linker) wasmtime_component_linker_delete(linker);
  wasmtime_store_delete(store);
  return ok;
}

static int load(Program *p, const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  long size = fseek(f, 0, SEEK_END) ? -1 : ftell(f);
  int ok = size > 0 && size < 49L * 1024 * 1024 && !fseek(f, 0, SEEK_SET);
  uint8_t *bytes = ok ? malloc((size_t)size) : NULL;
  ok = bytes && fread(bytes, 1, (size_t)size, f) == (size_t)size && !ferror(f);
  if (fclose(f)) ok = 0;
  if (ok) ok = checked(wasmtime_component_new(p->engine, bytes, (size_t)size, &p->component));
  free(bytes);
  if (!ok) return 0;
  p->entry = wasmtime_component_get_export_index(p->component, NULL, "run", 3);
  return p->entry != NULL;
}

int main(int argc, char **argv) {
  if (argc < 2 || argc > 3) return 2;
  int extra = argc == 3 && !strcmp(argv[2], "--edges");
  int prefixes = argc == 3 && !strcmp(argv[2], "--prefixes");
  int omit = argc == 3 && !strcmp(argv[2], "--omit-events");
  if (argc == 3 && !extra && !prefixes && !omit) return 2;
  Program program = {0};
  wasm_config_t *cfg = wasm_config_new();
  if (!cfg) return 1;
  wasmtime_config_wasm_component_model_set(cfg, true);
  wasmtime_config_parallel_compilation_set(cfg, false);
  wasmtime_config_memory_reservation_set(cfg, 65536);
  wasmtime_config_memory_reservation_for_growth_set(cfg, 0);
  wasmtime_config_memory_guard_size_set(cfg, 0);
  program.engine = wasm_engine_new_with_config(cfg);
  if (!program.engine) return 1;
  int ok = load(&program, argv[1]);
  char line[256];
  unsigned count = 0;
  while (ok && fgets(line, sizeof line, stdin)) {
    ok = (!extra || count < EDGE_COUNT) &&
         row(&program, line, extra ? &edges[count] : NULL, prefixes, omit);
    count++;
  }
  if (program.entry) wasmtime_component_export_index_delete(program.entry);
  if (program.component) wasmtime_component_delete(program.component);
  wasm_engine_delete(program.engine);
  if (!ok || ferror(stdin) || !count || (extra && count != EDGE_COUNT)) {
    fprintf(stderr, "component host failed at row %u\n", count);
    return 1;
  }
  return 0;
}
