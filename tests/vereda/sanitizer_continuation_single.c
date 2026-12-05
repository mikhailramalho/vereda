// RUN: --ub-signed-overflow-check
// EXPECT: FAILED +\[main\.arithmetic-overflow\.1\].*arithmetic overflow on add$
// EXPECT-NOT: arithmetic-overflow.2
// EXPECT-NOT: __builtin_unreachable
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
int main(void) {
  int x = INT_MAX;
  ++x;
  _BitInt(7) b = 63;
  ++b;
  return 0;
}
