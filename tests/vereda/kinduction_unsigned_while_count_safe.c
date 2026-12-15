// RUN: --k-induction --max-k-step 16
// MODE: FUTURE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// As kinduction_unsigned_bit_count_safe, written as a while loop.
#include <assert.h>
unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned s = 0;
  unsigned i = 0;
  while (i < n) {
    s += i & 1;
    i++;
  }
  assert(s <= n);
  return 0;
}
