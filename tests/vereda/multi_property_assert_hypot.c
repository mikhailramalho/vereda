// Under --multi-property the assertions after one that the hypot model
// folds to false are still checked (#540).
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 13  __assert_fail$
// EXPECT: ^  FAILED       \[main\.assertion\.2\]  line 14  __assert_fail$
// EXPECT: ^  FAILED       \[main\.assertion\.3\]  line 15  __assert_fail$
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <math.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  assert(hypot(3.0, 4.0) == 6.0);
  assert(x != 2);
  assert(x != 3);
  return 0;
}
