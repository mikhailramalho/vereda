// RUN: --incremental-bmc --max-k-step 3 --no-summarize-array-loops
// EXPECT: Bound 2 too small: unwinding assertion loop 0 function strcmp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// strcmp's header only loads and checks the loads: a check marker is no
// program effect, so the header keeps the cut before it.
#include <string.h>
extern void __VERIFIER_assert(int);
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char first = __VERIFIER_nondet_char();
  char a[3] = {first, 'b', 0}, b[3] = {first, 'b', 0};
  __VERIFIER_assert(strcmp(a, b) == 0);
}
