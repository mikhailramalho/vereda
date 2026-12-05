// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// sv-benchmarks' guard helper: inlined into main once its abort becomes an
// assumption, so the loop sees it (#361).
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
