#ifndef USHER_CUBE_AUTHORITY_H
#define USHER_CUBE_AUTHORITY_H

#include <stddef.h>

/* Return nonzero when the spelling, with its final '?', is an
   authority form. The lexer and cube_reserved reserve these names. */
int authority_name(const char *s, size_t length);

#endif
