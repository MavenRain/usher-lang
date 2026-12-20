#ifndef USHER_TEST_COMMANDS_H
#define USHER_TEST_COMMANDS_H

#include <stdio.h>

extern const char *compiler;
extern FILE *trace;
extern char out[524288], err[524288];
extern unsigned failures;
int fail(const char *format, ...);
int read_file(const char *path, char *data, size_t cap);
int write_file(const char *path, const char *data);
int run(const char *input, const char **args, int status, const char *code);
int expected(const char *what, const char *want);
int refused_at(const char *path, const char *code, const char *subject);
int assemble(const char *path, const char *const *parts);
int run_sources(void);
void run_modules(void);
void native_checks(void);
void component_checks(void);
int compare_rows(const char *file, const char *input, const char *answers, unsigned n,
                 const char *actual);
void native_scalar(const char *source, const char *abi, const char *calls,
                   const char *answers, unsigned count);
void store_tests(void);
int terminal_sources(void);
int search_sources(void);
int embedding_sources(void);
int protocol_sources(void);
int store_refusal(const char *path, const char *code);
int store_program(const char *path, int kernel);
int store_eval(const char **args, const char *want);

#define CALL(s,c,...) run(NULL, (const char *[]){__VA_ARGS__,NULL}, s, c)
#define OK(...) CALL(0, NULL, __VA_ARGS__)

#endif
