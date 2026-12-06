// RUN: --incremental-bmc --max-k-step 3 --no-summarize-array-loops
// EXPECT: Bound 2 too small: unwinding assertion loop 0 function strcmp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// strcmp's header only loads and checks the loads: a check marker is no
// program effect, so the header keeps the cut before it.
#include <string.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char a[3] = "ab", b[3] = "ab";
  __VERIFIER_assert(strcmp(a, b) == 0);
}
