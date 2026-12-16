#ifndef USHER_CUBE_KERNEL_H
#define USHER_CUBE_KERNEL_H

#include "front/core.h"

int cube_marker(const Term *type);
int cube_name(const Machine *m, const char *name);
int cube_reserved(const char *name);
int cube_check(Machine *m, const Decl *d);

#endif
