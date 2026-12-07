// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// #853: source pointer slots and roots surviving a function return.
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static void save(void **out) { void *p = malloc(10); memcpy(out, &p, sizeof p); }
int main(void) { void *p; save(&p); free(p); }
