// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Keep the old exact-%c path separate from the new saturated interval.
#include <assert.h>
#include <stdio.h>
int main(void) {
  int n = 0;
  printf("%4294967296c%n", 1, &n);
  assert(n == 0);
  return 0;
}
