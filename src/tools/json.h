/* A bounded JSON document for a single stdio request. */
#ifndef USHER_TOOLS_JSON_H
#define USHER_TOOLS_JSON_H

#include <stddef.h>

#define LINE_BYTES ((size_t)8 << 20)
#define JSON_VALUES 2048
#define JSON_DEPTH 64

typedef struct {
  const char *data;
  size_t len;
} Slice;

typedef enum { OBJECT, ARRAY, STRING, INTEGER, OTHER } Kind;

typedef struct ValueNode ValueNode;
struct ValueNode {
  Kind kind;
  Slice key;             /* decoded field name, if any */
  Slice string;          /* decoded string value */
  Slice raw;             /* preserves the exact spelling of a request ID */
  const ValueNode *end;  /* one past the subtree in preorder */
};

typedef struct {
  ValueNode nodes[JSON_VALUES];
  char decoded[LINE_BYTES];
} Document;

const ValueNode *read_json(Document *doc, const char *line, size_t len);
const ValueNode *member(const ValueNode *object, const char *key);
int is_string(const ValueNode *value, const char *s);

#endif
