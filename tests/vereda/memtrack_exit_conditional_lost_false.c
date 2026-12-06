// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -m32
// EXPECT: ^FALSE_MEMTRACK$
// Only the overwrite path loses its first allocation.
#include <stdlib.h>
extern _Bool __VERIFIER_nondet_bool(void);
int main(void) {
  int *p = malloc(4);
  if (__VERIFIER_nondet_bool())
    p = malloc(4);
  free(p);
  exit(0);
}
