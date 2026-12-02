// difftime(a, 0) is a, so asserting it is never 3 must fail (for a == 3
// only).
// EXPECT: ^VERIFICATION FAILED$
#include <time.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  time_t a = __VERIFIER_nondet_int() ? 3 : 4;
  __VERIFIER_assert(difftime(a, 0) != 3.0);
  return 0;
}
