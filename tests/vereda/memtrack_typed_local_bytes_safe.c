// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// #853: source pointer slots and roots surviving a function return.
// The bytes hold the whole pointer: a root, as for LeakSanitizer (#2428).
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static void save(char *bytes) { void *p = malloc(10); memcpy(bytes, &p, sizeof p); }
int main(void) { char bytes[sizeof(void *)]; save(bytes); void *p; memcpy(&p, bytes, sizeof p); free(p); }
