// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5 --no-scalar-reachability
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: k-induction
// The asm can write x, while the unsigned parity invariant is preserved.
int main(void) {
  unsigned i = 0;
  int x = 0;
  while (__VERIFIER_nondet_int()) {
    __asm__ volatile("movl $1, (%0)" : : "r"(&x) : "memory");
    i += 2;
    if (i & 1) reach_error();
  }
  return 0;
}
