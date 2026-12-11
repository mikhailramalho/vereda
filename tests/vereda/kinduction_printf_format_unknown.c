// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: a loop transition storing possible pointer provenance with an external call
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The GNU I flag is valid for printf, but printed does not parse it.
// With no mutable pointer arguments the generic call audit admits it. The
// external header havoc still conservatively refuses x's load-derived store.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#include <stdio.h>
static unsigned x;
static void count(void) {
  x = 0;
  while (x < 100) {
    printf("%I*u", 1, x);
    x += __VERIFIER_nondet_uint() & 1;
  }
}
int main(void) {
  count();
  __VERIFIER_assert(x == 100);
}
