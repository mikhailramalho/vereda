// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int()) {
    __asm__ goto("jmp %l0" : : : : escaped);
    i += 2;
    if (i & 1) reach_error();
  }
escaped:
  return 0;
}
