// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// #853: source pointer slots and roots surviving a function return.
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
struct box { char bytes[sizeof(void *)]; void *p[2]; } root;
static void save(void) { void *p = malloc(10); memcpy(&root.p[1], &p, sizeof p); }
int main(void) { save(); free(root.p[1]); root.p[1] = 0; }
