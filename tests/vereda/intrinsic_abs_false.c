// abs(x) is 5 only for x = 5 and x = -5, so the assertion fails for those.
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int x = __VERIFIER_nondet_int();
  __VERIFIER_assert(abs(x) != 5);
  return 0;
}
