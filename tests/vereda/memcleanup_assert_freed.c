// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^TRUE$
// valid-memcleanup: the object is freed before a failed assert ends the
// program (#754).
#include <assert.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  int *p = malloc(sizeof *p);
  free(p);
  assert(n == 0);
  return 0;
}
