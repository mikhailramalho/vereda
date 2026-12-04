// RUN: --ub-signed-overflow-check --multi-property
// EXPECT: FAILED +\[main\.arithmetic-overflow\.1\].*arithmetic overflow on add$
// EXPECT: FAILED +\[main\.arithmetic-overflow\.2\].*arithmetic overflow on add$
// EXPECT-NOT: main\.arithmetic-overflow\.3
// EXPECT-NOT: FAILED +\[main\.assertion
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int x = __VERIFIER_nondet_int();
  ++x;
  _BitInt(7) b = 63;
  ++b;
  __VERIFIER_assert(b == -64);
  if (x != x) {
    _BitInt(7) dead = 63;
    ++dead;
    __builtin_unreachable();
  }
  return 0;
}
