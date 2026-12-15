// RUN: --k-induction --max-k-step 16
// MODE: CORE
// EXPECT: ^VERIFICATION FAILED$
// False twin of kinduction_unsigned_bit_count_safe: n = 0 gives s == n.
#include <assert.h>
unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned s = 0;
  for (unsigned i = 0; i < n; i++)
    s += i & 1;
  assert(s < n);
  return 0;
}
