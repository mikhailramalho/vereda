// Under --multi-property a path goes on past a failed <assert.h> assertion,
// even one whose condition the passes fold to false (#540).
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 13  __assert_fail$
// EXPECT: ^  FAILED       \[main\.assertion\.2\]  line 14  __assert_fail$
// EXPECT: ^  FAILED       \[main\.assertion\.3\]  line 15  __assert_fail$
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int one = 1;
  int x = __VERIFIER_nondet_int();
  assert(one + one == 3);
  assert(x != 2);
  assert(x != 3);
  return 0;
}
