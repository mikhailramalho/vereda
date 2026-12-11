// RUN: --unwind 64
// RUN: -m32 --unwind 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <math.h>
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *e;
  errno = 0;
  // The digits fit a double and the scale is a power of two, but the value
  // is past DBL_MAX: C17 7.22.1.3p10 returns HUGE_VAL and sets ERANGE.
  __VERIFIER_assert(strtod("0x1fp1020", &e) == HUGE_VAL);
  __VERIFIER_assert(*e == 0);
  __VERIFIER_assert(errno == ERANGE);
}
