// RUN: --unwind 12005
// EXPECT: ^VERIFICATION SUCCESSFUL$
// RUN: --incremental-bmc --unlimited-k-steps --k-step 2000
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Deep program recursion must walk on the heap call stack rather than
// overflowing the native C++ stack (#730).
#include <assert.h>

__attribute__((disable_tail_calls)) static int sum_down(int n) {
  if (n <= 0)
    return 0;
  return 1 + sum_down(n - 1);
}

int main(void) {
  int r = sum_down(12000);
  assert(r == 12000);
  return 0;
}
