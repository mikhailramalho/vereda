// RUN: --ub-signed-overflow-check --multi-property
// EXPECT: FAILED +\[main\.arithmetic-overflow\.1\].*arithmetic overflow on add$
// EXPECT: FAILED +\[main\.arithmetic-overflow\.2\].*arithmetic overflow on add$
// EXPECT: FAILED +\[main\.arithmetic-overflow\.3\].*arithmetic overflow on sub$
// EXPECT: FAILED +\[main\.arithmetic-overflow\.4\].*arithmetic overflow on mul$
// EXPECT-NOT: __builtin_unreachable
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
int main(void) {
  int i = INT_MAX;
  ++i;
  _BitInt(7) b = 63;
  ++b;
  _BitInt(7) c = -64;
  --c;
  _BitInt(7) d = 32;
  d *= (_BitInt(7))2;
  return 0;
}
