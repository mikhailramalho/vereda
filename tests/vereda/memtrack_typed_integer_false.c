// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// #853: source pointer slots and roots surviving a function return.
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
uintptr_t bits;
static void save(void) { void *p = malloc(10); memcpy(&bits, &p, sizeof p); }
int main(void) { save(); void *p; memcpy(&p, &bits, sizeof p); free(p); }
