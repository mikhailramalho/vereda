// RUN: --k-induction --max-k-step 16
// MODE: FUTURE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two unsigned counters, one stepping by at most the other's step; needs s <= t.
#include <assert.h>
unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned s = 0;
  unsigned t = 0;
  for (unsigned i = 0; i < n; i++) {
    s += i & 1;
    t++;
  }
  assert(s <= t);
  return 0;
}
