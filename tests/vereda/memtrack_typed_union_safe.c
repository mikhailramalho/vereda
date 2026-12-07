// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// #853: source pointer slots and roots surviving a function return.
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
union box { void *p; char bytes[sizeof(void *)]; } root;
static void save(void) { void *p = malloc(10); memcpy(root.bytes, &p, sizeof p); }
int main(void) { save(); void *p; memcpy(&p, root.bytes, sizeof p); free(p); }
