// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT-NOT: ^TRUE$
// Returning from a callee does not end the run, and the assumption is of
// the side that goes on: an odd n returns and loops for ever (#361).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void odd_only(unsigned n) {
  if (n % 2)
    return;
  abort();
}

int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  odd_only(n);
  for (unsigned i = 0; i != n; i += 2)
    ;
  return 0;
}
