// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// #853: return values and independent return checkpoints.
#include <stdlib.h>
union result { void *p; unsigned char bytes[sizeof(void *)]; };
static union result make(void) { union result r; r.p = malloc(10); return r; }
int main(void) { union result r = make(); free(r.p); }
