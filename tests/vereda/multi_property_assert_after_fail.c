// Under --multi-property the second assertion is checked on the path where
// the first failed, the only one where it can fail too (#540).
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 11  __assert_fail$
// EXPECT: ^  FAILED       \[main\.assertion\.2\]  line 12  __assert_fail$
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  assert(x != 2);
  assert(x != 2);
  return 0;
}
