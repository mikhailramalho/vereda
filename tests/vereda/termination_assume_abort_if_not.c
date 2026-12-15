// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// MODE: FUTURE
// Vereda: verdict FAILED
// Currently UNKNOWN: the bounded walk reports a failed unwinding assertion.
// EXPECT: ^TRUE$
// The guard helper's finite abort path constrains entry to the loop.
// Ranking needs that interprocedural prefix constraint (#1912).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void assume_abort_if_not(int cond) {
  if (!cond)
    abort();
}

int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  assume_abort_if_not(n % 2 == 0);
  for (unsigned i = 0; i != n; i += 2)
    ;
  return 0;
}
