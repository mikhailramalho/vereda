// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_error(void);
#include <stdio.h>
static int count;
int main(void) {
  // A later iteration observes the count stored by the first call.
  for (unsigned i = 0; i < 100; ++i) {
    if (i == 0) printf("x%n", &count);
    if (i == 5 && count == 1) __VERIFIER_error();
  }
}
