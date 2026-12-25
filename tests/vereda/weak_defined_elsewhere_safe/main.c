// Another file of the program defines the weak symbols.
// RUN: --incremental-bmc --k-induction
// FILES: helper.c
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
extern int w __attribute__((weak));
extern int f(int) __attribute__((weak));
int main(void) {
  assert(&w && w == 5);
  assert(f && f(1) == 2);
  return 0;
}
