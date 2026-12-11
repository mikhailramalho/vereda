// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A named global is a root even without a pointer operand.
int written;
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int()) {
    if (i > 1 && written != 0) reach_error();
    __asm__ volatile("movl $1, written(%%rip)" : : : "memory");
    ++i;
  }
  return 0;
}
