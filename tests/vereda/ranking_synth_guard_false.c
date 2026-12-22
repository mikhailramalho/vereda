// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The first guard constrains only the initial value, not the latch value.
#include <limits.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), i = 0;
  if (n == UINT_MAX)
    return 0;
  while (i < n) {
    unsigned j = 0;
    while (j <= n)
      ++j;
    ++i;
    n = i == 1 ? UINT_MAX : 0;
  }
  return 0;
}
