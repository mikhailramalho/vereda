// Under --multi-property, past an assertion folded to false, the later
// assertions that hold on every path are checked and pass (#540).
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 16  __assert_fail$
// EXPECT: ^  SUCCESS      \[main\.assertion\.2\]  line 17  __assert_fail$
// EXPECT: ^  SUCCESS      \[main\.assertion\.3\]  line 18  __assert_fail$
// EXPECT: ^Properties: 3 checked, 2 passed, 1 failed, 0 not checked$
#include <assert.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int one = 1;
  unsigned a = __VERIFIER_nondet_uint();
  unsigned b = __VERIFIER_nondet_uint();
  __VERIFIER_assume(a < 10 && b < 10);
  assert(one + one == 3);
  assert(a * b != 11);
  assert(a * b != 13);
  return 0;
}
