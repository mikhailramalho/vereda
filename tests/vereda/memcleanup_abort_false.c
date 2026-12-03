// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^FALSE_MEMCLEANUP$
// valid-memcleanup: abort ends the program, here with the object not freed,
// as SV-COMP and ESBMC count that end too (#754). The other path frees it.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int *p = malloc(sizeof *p);
  if (__VERIFIER_nondet_int())
    abort();
  free(p);
  return 0;
}
