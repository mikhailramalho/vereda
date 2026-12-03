// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^FALSE_MEMCLEANUP$
// valid-memcleanup: a failed assert ends the program through __assert_fail,
// here with the object not freed (#754). The assertion holds when n is 0.
#include <assert.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  int *p = malloc(sizeof *p);
  assert(n == 0);
  free(p);
  return 0;
}
