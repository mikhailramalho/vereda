// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// A run failing the guard ends at abort, so the loop may assume it (#361).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) {}

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (!(n >= 0 && n % 2 == 0)) {
    reach_error();
    abort();
  }
  for (int i = 0; i != n; i += 2)
    ;
  return 0;
}
