// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -m32
// EXPECT: ^TRUE$
// Each side retains its current p; a guarded update must keep the other.
#include <stdlib.h>
extern _Bool __VERIFIER_nondet_bool(void);
int main(void) {
  int *p = malloc(4);
  if (__VERIFIER_nondet_bool()) {
    free(p);
    p = malloc(4);
  }
  exit(0);
}
