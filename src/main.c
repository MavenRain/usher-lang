/* The langc command line. SHARED by the tcc kits.
   Exit 0: ok. Exit 1: the program is refused. Exit 2: usage or IO. */
#include <signal.h>
#include <stdio.h>
#include <string.h>

#include "front/check.h"
#include "front/front.h"
#include "front/lower.h"
#include "c11.h"
#include "run.h"
#include "target.h"
#include "store/store.h"
#include "tools/tools.h"

typedef enum {
  CMD_CHECK,
  CMD_EVAL,
  CMD_IR,
  CMD_ABI,
  CMD_BUILD
} Command;

typedef struct {
  Command command;
  const char *prog_path;
  const char *entry;
  char **args;
  int arg_count;
  const char *out_path;
  int runtime;
  int c11;
  RunFormat format;
} Options;

static const struct {
  const char *word;
  Command command;
} COMMANDS[] = {
  {"check", CMD_CHECK},
  {"eval", CMD_EVAL},
  {"ir", CMD_IR},
  {"abi", CMD_ABI},
  {"build", CMD_BUILD},
};

static int usage(FILE *out) {
  fputs("usage: langc check PROG\n"
        "       langc check --json FILE\n"
        "       langc fmt [--check] FILE\n"
        "       langc mcp\n"
        "       langc eval PROG NAME [ARGS...]\n"
        "       langc ir PROG\n"
        "       langc abi PROG\n"
        "       langc build PROG -o OUT [--runtime]\n"
        "       langc build PROG -o OUT --run POLICY\n"
        "       langc build PROG -o OUT --c11 [--run POLICY]\n"
        "       langc build PROG -o OUT --component --run POLICY\n"
        "       langc --db FILE [--namespace NAME] COMMAND\n"
        "       langc --help\n", out);
  return 2;
}

static int find_command(const char *word, Command *out) {
  for (size_t i = 0; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
    if (strcmp(COMMANDS[i].word, word) == 0) {
      *out = COMMANDS[i].command;
      return 1;
    }
  }
  return 0;
}

static int parse_build_options(int argc, char **argv, Options *opt, Diag *diag) {
  for (int i = 3; i < argc; i++) {
    if (strcmp(argv[i], "--component") == 0) {
      if (opt->format == RUN_COMPONENT)
        return diag_fail(diag, "USAGE", NULL, "expected one --component");
      opt->format = RUN_COMPONENT;
      continue;
    }
    if (strcmp(argv[i], "--c11") == 0) {
      if (opt->c11) return diag_fail(diag, "USAGE", NULL, "expected one --c11");
      opt->c11 = 1;
      continue;
    }
    if (strcmp(argv[i], "--run") == 0) {
      if (opt->entry || i + 1 == argc || !strcmp(argv[i + 1], "--component") ||
          (opt->format == RUN_COMPONENT && argv[i + 1][0] == '-'))
        return diag_fail(diag, "USAGE", NULL, "expected one --run POLICY");
      opt->entry = argv[++i];
      continue;
    }
    int is_out = strcmp(argv[i], "-o") == 0 && i + 1 < argc;
    int is_runtime = strcmp(argv[i], "--runtime") == 0;
    if (!is_out && !is_runtime) return diag_fail(diag, "USAGE", NULL, "unknown build argument '%s'", argv[i]);
    opt->out_path = is_out ? argv[i + 1] : opt->out_path;
    opt->runtime |= is_runtime;
    i += is_out;
  }
  if (opt->format == RUN_COMPONENT && (!opt->entry || opt->c11 || opt->runtime))
    return diag_fail(diag, "USAGE", NULL, "--component requires --run alone");
  if (opt->c11 && opt->runtime)
    return diag_fail(diag, "USAGE", NULL, "--c11 cannot take --runtime");
  if (opt->entry && opt->runtime)
    return diag_fail(diag, "USAGE", NULL, "--run cannot take --runtime");
  return opt->out_path != NULL ? 1 : diag_fail(diag, "USAGE", NULL, "build needs -o OUT");
}

static int parse_options(int argc, char **argv, Options *opt, Diag *diag) {
  memset(opt, 0, sizeof *opt);
  if (argc < 3 || !find_command(argv[1], &opt->command)) {
    return diag_fail(diag, "USAGE", NULL, "expected a command and a program path");
  }
  opt->prog_path = argv[2];
  switch (opt->command) {
    case CMD_CHECK:
    case CMD_IR:
    case CMD_ABI:
      return argc == 3 ? 1 : diag_fail(diag, "USAGE", NULL, "too many arguments");
    case CMD_EVAL:
      if (argc < 4) return diag_fail(diag, "USAGE", NULL, "eval needs a definition name");
      opt->entry = argv[3];
      opt->args = argv + 4;
      opt->arg_count = argc - 4;
      return 1;
    case CMD_BUILD:
      return parse_build_options(argc, argv, opt, diag);
  }
  return 0;
}

static int run_target(const Options *opt, IrProgram prog, Diag *diag) {
  FILE *out;
  size_t i;
  int ok = 1;
  switch (opt->command) {
    case CMD_IR:
      ir_print(&prog, stdout);
      return 0;
    case CMD_ABI:
      for (i = 0; i < prog.func_count && ok; i++) ok = target_abi_line(&prog.funcs[i], stdout, stderr);
      return ok ? 0 : 1;
    case CMD_CHECK:
    case CMD_EVAL:
    case CMD_BUILD:
      break;
  }
  out = fopen(opt->out_path, "wb");
  if (out == NULL) {
    diag_fail(diag, "IO", NULL, "cannot write '%s'", opt->out_path);
    return 2;
  }
  ok = target_write(&prog, opt->runtime ? TARGET_PART_RUNTIME : TARGET_PART_MAIN, out, stderr);
  {
    int io_err = ferror(out);
    int closed = fclose(out) == 0;
    if (ok && !closed) {
      diag_fail(diag, "IO", NULL, "cannot close '%s'", opt->out_path);
      return 2;
    }
    if (!ok) return io_err || !closed ? 2 : 1;
  }
  return 0;
}

static int run(const Options *opt, Arena *arena, Diag *diag) {
  char *text = NULL;
  size_t len = 0;
  if (!read_source(arena, opt->prog_path, &text, &len, diag)) return 2;
  Machine machine;
  IrProgram prog;
  if (!prepare_program(arena, opt->prog_path, text, len, &machine, &prog, NULL, diag)) return 1;
  if (opt->command == CMD_BUILD && opt->entry && !opt->c11)
    return build_run(arena, &prog, opt->entry, opt->out_path, opt->format, diag);
  if (!evaluation_room(arena, diag)) return 1;
  if (opt->c11)
    return build_c11(&machine, &prog, opt->entry, opt->out_path);
  switch (opt->command) {
    case CMD_CHECK:
      puts("ok");
      return 0;
    case CMD_EVAL:
      return eval_command(&machine, opt->entry, opt->args, opt->arg_count, stdout, stderr);
    case CMD_IR:
    case CMD_ABI:
    case CMD_BUILD:
      break;
  }
  return run_target(opt, prog, diag);
}

int main(int argc, char **argv) {
  int fmt = argc >= 2 && !strcmp(argv[1], "fmt");
  int json = argc >= 3 && !strcmp(argv[1], "check") && !strcmp(argv[2], "--json");
  int mcp = argc >= 2 && !strcmp(argv[1], "mcp");
  int help = argc == 2 && !strcmp(argv[1], "--help");
  if (fmt || json || mcp || help) {
#ifdef SIGPIPE
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) return 2;
#endif
    if (fmt) return format_command(argc - 2, argv + 2);
    if (json) return json_command(argc == 4 ? argv[3] : NULL);
    if (help) {
      usage(stdout);
      return fflush(stdout) || ferror(stdout) ? 2 : 0;
    }
    if (argc == 2) return mcp_command();
    fputs("usage: langc mcp\n", stderr);
    return 2;
  }
  Diag diag;
  diag_init(&diag);
  if (argc > 1 && !strcmp(argv[1], "--db")) {
    Arena storage;
    arena_init(&storage, ARENA_LIMIT_BYTES);
    int status = store_command(&storage, argc - 2, argv + 2, &diag);
    arena_release(&storage);
    return status;
  }
  Options opt;
  if (!parse_options(argc, argv, &opt, &diag)) {
    diag_print(&diag, stderr);
    return usage(stderr);
  }
  Arena arena;
  arena_init(&arena, ARENA_LIMIT_BYTES);
  int status = run(&opt, &arena, &diag);
  arena_release(&arena);
  if (status != 0 && diag.set) diag_print(&diag, stderr);
  return status;
}
