// RUN: --overflow-check --ub-shift-check --multi-property
// EXPECT: FAILED +\[main\.arithmetic-overflow\.1\]  line 10  arithmetic overflow on shl$
// EXPECT: FAILED +\[main\.arithmetic-overflow\.2\]  line 12  arithmetic overflow on add$
// EXPECT-NOT: shift-undefined-behavior
// EXPECT-NOT: __builtin_unreachable
// EXPECT: ^VERIFICATION FAILED$
#include <limits.h>
int main(void) {
  int x = 1, s = 31;
  x = x << s;
  int i = INT_MAX;
  i++;
  return 0;
}
