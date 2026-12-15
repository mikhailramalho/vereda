// RUN: --k-induction --max-k-step 16
// MODE: FUTURE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As kinduction_unsigned_bit_count_safe, with the increment under a branch.
#include <assert.h>
unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned s = 0;
  for (unsigned i = 0; i < n; i++)
    if (i & 1)
      s++;
  assert(s <= n);
  return 0;
}
