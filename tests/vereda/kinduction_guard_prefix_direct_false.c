// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The memset is no direct store, so the affine store's prefix does not cover
// everything the loop writes.
#include <string.h>
extern void __VERIFIER_error(void);
static unsigned values[100];
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    values[i] = 0;
    if (i == 0) memset(&values[96], 1, 4 * sizeof values[0]);
    if (i == 5 && values[99] != 0) __VERIFIER_error();
  }
}
