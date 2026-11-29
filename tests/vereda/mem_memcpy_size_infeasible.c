// A memcpy and a memset of a nondet size on a path no execution takes
// (a < b < c < a) change nothing that a later assertion can see.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  char src[8] = {1, 2, 3, 4, 5, 6, 7, 8}, dst[8] = {0};
  unsigned a = __VERIFIER_nondet_uint(), b = __VERIFIER_nondet_uint();
  unsigned c = __VERIFIER_nondet_uint(), n = __VERIFIER_nondet_uint();
  if (a < b && b < c && c < a) {
    memcpy(dst, src, n);
    memset(dst, 1, n);
    __VERIFIER_assert(0);
  }
  __VERIFIER_assert(dst[0] == 0);
  return 0;
}
