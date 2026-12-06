// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^TRUE$
// A failed assert ends the run (#361).
#include <assert.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  assert(n % 2 == 0);
  for (unsigned i = 0; i != n; i += 2)
    ;
  return 0;
}
