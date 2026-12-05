// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT-NOT: ^TRUE$
// The branch to abort loops first, so an odd n never reaches it (#361).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  if (n % 2) {
    while (n)
      n += 2;
    abort();
  }
  for (unsigned i = 0; i != n; i += 2)
    ;
  return 0;
}
