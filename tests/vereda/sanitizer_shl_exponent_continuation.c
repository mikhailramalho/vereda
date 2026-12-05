// RUN: --overflow-check --ub-shift-check --multi-property
// EXPECT: FAILED +\[main\.shift-undefined-behavior\.1\]  line 11  undefined behavior on shift operation shl$
// EXPECT: FAILED +\[main\.arithmetic-overflow\.1\]  line 13  arithmetic overflow on add$
// EXPECT-NOT: arithmetic overflow on shl
// EXPECT-NOT: __builtin_unreachable
// EXPECT: ^VERIFICATION FAILED$
// UBSan reports only the exponent here; ESBMC also reports an overflow on shl.
#include <limits.h>
int main(void) {
  int x = 1, s = 40;
  x = x << s;
  int i = INT_MAX;
  i++;
  return 0;
}
