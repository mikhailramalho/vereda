// Under --multi-property a path goes on past a failed <assert.h> assertion
// whose condition clang folds to false itself (#540).
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 12  __assert_fail$
// EXPECT: ^  FAILED       \[main\.assertion\.2\]  line 13  __assert_fail$
// EXPECT: ^  FAILED       \[main\.assertion\.3\]  line 14  __assert_fail$
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  assert(1 + 1 == 3);
  assert(x != 2);
  assert(x != 3);
  return 0;
}
