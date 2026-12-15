// RUN: --k-induction --max-k-step 16
// MODE: FUTURE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An unsigned counter grows by at most one per iteration, so s <= i <= n; k-induction needs s <= i, which the unsigned candidates do not give yet.
#include <assert.h>
unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned s = 0;
  for (unsigned i = 0; i < n; i++)
    s += i & 1;
  assert(s <= n);
  return 0;
}
