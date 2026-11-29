// n <= m <= 8 keeps n below 9, which the solver shows but the path's bounds
// do not (n's bound comes from m's before m has one): the memset still stays
// within buf.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  char buf[16];
  memset(buf, 1, sizeof buf);
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  if (n <= m && m <= 8) {
    memset(buf, 0, n);
    __VERIFIER_assert(buf[8] == 1 && buf[15] == 1);
    __VERIFIER_assert(n == 0 || buf[0] == 0);
    __VERIFIER_assert(n < 8 || buf[7] == 0);
  }
  return 0;
}
