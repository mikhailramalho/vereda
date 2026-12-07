// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// #853: return values and independent return checkpoints.
#include <stdlib.h>
struct result { void *p; void *q; };
static struct result make(void) { return (struct result){malloc(10), malloc(12)}; }
int main(void) { struct result r = make(); free(r.p); free(r.q); }
