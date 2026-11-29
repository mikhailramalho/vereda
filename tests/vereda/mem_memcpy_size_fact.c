// A memcpy whose nondet size the path fixes copies exactly that many bytes:
// n by a branch on n == 4, k by bounds alone (k >= 2, then k <= 2).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  char src[8] = {1, 2, 3, 4, 5, 6, 7, 8}, dst[8] = {0}, dst2[8] = {0};
  unsigned n = __VERIFIER_nondet_uint();
  if (n == 4)
    memcpy(dst, src, n);
  __VERIFIER_assert(n != 4 || (dst[3] == 4 && dst[4] == 0));
  __VERIFIER_assert(n == 4 || dst[0] == 0);
  unsigned k = __VERIFIER_nondet_uint();
  __VERIFIER_assume(k >= 2);
  if (k <= 2)
    memcpy(dst2, src, k);
  __VERIFIER_assert(k != 2 || (dst2[1] == 2 && dst2[2] == 0));
  __VERIFIER_assert(k == 2 || dst2[0] == 0);
  return 0;
}
