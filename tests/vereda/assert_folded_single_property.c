// Without --multi-property a path still ends at the first failed assertion,
// and the assertions after one folded to false are not checked (#540).
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 11  __assert_fail$
// EXPECT-NOT: main\.assertion\.2
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int one = 1;
  int x = __VERIFIER_nondet_int();
  assert(one + one == 3);
  assert(x != 2);
  return 0;
}
