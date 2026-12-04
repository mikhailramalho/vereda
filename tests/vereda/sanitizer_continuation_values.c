// RUN: --ub-signed-overflow-check --multi-property
// EXPECT: FAILED +\[main\.arithmetic-overflow\.1\].*arithmetic overflow on add$
// EXPECT: FAILED +\[main\.arithmetic-overflow\.2\].*arithmetic overflow on sub$
// EXPECT-NOT: FAILED +\[main\.assertion
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
extern void __VERIFIER_assert(int);
int main(void) {
  int x = INT_MAX;
  ++x;
  __VERIFIER_assert(x == INT_MIN);
  --x;
  __VERIFIER_assert(x == INT_MAX);
  _BitInt(7) b = 62;
  ++b;
  __VERIFIER_assert(b == 63);
  return 0;
}
