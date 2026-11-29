// The copies of n bytes with n fixed at 4 by a branch, and of k bytes with
// k fixed at 2 by bounds, leave dst[4] and dst2[2] alone: each assertion
// fails exactly when its size has that value.
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 18  __VERIFIER_assert$
// EXPECT: ^  FAILED       \[main\.assertion\.2\]  line 23  __VERIFIER_assert$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  char src[8] = {1, 2, 3, 4, 5, 6, 7, 8}, dst[8] = {0}, dst2[8] = {0};
  unsigned n = __VERIFIER_nondet_uint();
  if (n == 4)
    memcpy(dst, src, n);
  __VERIFIER_assert(n != 4 || dst[4] == 5);
  unsigned k = __VERIFIER_nondet_uint();
  __VERIFIER_assume(k >= 2);
  if (k <= 2)
    memcpy(dst2, src, k);
  __VERIFIER_assert(k != 2 || dst2[2] == 3);
  return 0;
}
