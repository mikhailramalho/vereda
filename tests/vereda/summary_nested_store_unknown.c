// An inner loop without a small static bound must retain its normal walk.
// RUN: --unwind 4
// EXPECT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
#include <stddef.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static unsigned out[16];
int main(void) {
  unsigned m = __VERIFIER_nondet_uint();
  __VERIFIER_assume(m >= 8 && m <= 16);
  for (size_t i = 0; i < 16; ++i) {
    unsigned sum = 0;
    for (size_t k = 0; k < m; ++k)
      ++sum;
    out[i] = sum;
  }
  __VERIFIER_assert(out[15] == m);
}
