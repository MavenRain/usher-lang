/* Private binary writer shared by the scalar and run targets. */
#ifndef USHER_WASM_H
#define USHER_WASM_H

#include <stdint.h>
#include <stdio.h>

enum {
  OP_IF = 0x04,
  OP_ELSE = 0x05,
  OP_END = 0x0B,
  OP_RETURN = 0x0F,
  OP_CALL = 0x10,
  OP_SELECT = 0x1B,
  OP_LOCAL_GET = 0x20,
  OP_LOCAL_SET = 0x21,
  OP_GLOBAL_GET = 0x23,
  OP_GLOBAL_SET = 0x24,
  OP_I64_LOAD8_U = 0x31,
  OP_I64_STORE = 0x37,
  OP_I64_STORE8 = 0x3C,
  OP_I32_CONST = 0x41,
  OP_I64_CONST = 0x42,
  OP_I64_EQZ = 0x50,
  OP_I64_EQ = 0x51,
  OP_I64_LT_U = 0x54,
  OP_I64_GT_U = 0x56,
  OP_I64_LE_U = 0x58,
  OP_I64_GE_U = 0x5A,
  OP_I64_ADD = 0x7C,
  OP_I64_SUB = 0x7D,
  OP_I64_MUL = 0x7E,
  OP_I64_DIV_U = 0x80,
  OP_I64_AND = 0x83,
  OP_I64_OR = 0x84,
  OP_I64_SHR_U = 0x88,
  OP_I32_WRAP_I64 = 0xA7,
  OP_I64_EXTEND_I32_U = 0xAD,
  TYPE_I64 = 0x7E,
  TYPE_FUNC = 0x60,
  TYPE_EMPTY = 0x40
};

enum {
  SECTION_TYPE = 1,
  SECTION_IMPORT = 2,
  SECTION_FUNCTION = 3,
  SECTION_MEMORY = 5,
  SECTION_GLOBAL = 6,
  SECTION_EXPORT = 7,
  SECTION_CODE = 10
};

/* A byte sink. With out == NULL it only counts. */
typedef struct {
  FILE *out;
  size_t count;
  FILE *err;
} Sink;

typedef int (*Part)(Sink *s, const void *arg);

int put_byte(Sink *s, unsigned v);
int put_uleb(Sink *s, uint64_t v);
int put_name(Sink *s, const char *name);
int sized(Sink *s, Part part, const void *arg);
int section(Sink *s, unsigned id, Part part, const void *arg);
int op2(Sink *s, unsigned op, uint64_t imm);
int i64_const(Sink *s, uint64_t v);
int part_entry(Sink *s, const void *arg);
int wasm_header(Sink *s);

#endif
