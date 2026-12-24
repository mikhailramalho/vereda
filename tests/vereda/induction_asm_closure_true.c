// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5 --no-scalar-reachability
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: k-induction
// Follow two stored pointer edges, just as the BMC memory clobber does.
int main(void) {
  int x = 0;
  int *p = &x;
  int **q = &p;
  unsigned i = 0;
  while (__VERIFIER_nondet_int()) {
    if (i & 1) reach_error();
    __asm__ volatile("movq (%0), %%rax; movq (%%rax), %%rax; movl $1, (%%rax)"
                     : : "r"(&q) : "rax", "memory");
    i += 2;
  }
  return 0;
}
