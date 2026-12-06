// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// exit ends the run like abort; an unknown bodyless call on the way returns
// or blocks, and neither keeps the run going (#361).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void log_failure(int);

int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  if (n % 2) {
    log_failure(n);
    exit(1);
  }
  for (unsigned i = 0; i != n; i += 2)
    ;
  return 0;
}
