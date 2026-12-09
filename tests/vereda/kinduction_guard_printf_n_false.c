// RUN: --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The destination written through this effect must belong to the havoc plan.
extern void __VERIFIER_error(void);
#include <stdio.h>
static void advance(int *p) { printf("x%n", p); }
int main(void) {
  int value = 0;
  for (unsigned i = 0; i < 100; ++i) {
    if (value == 1) __VERIFIER_error();
    advance(&value);
  }
}
