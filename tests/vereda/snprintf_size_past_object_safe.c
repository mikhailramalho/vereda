// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A size past the object is no error while the text and its terminator fit.
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char buf[4];
  int w = __VERIFIER_nondet_int(), n = __VERIFIER_nondet_int();
  if (w < 0 || w > 3 || n < 5 || n > 100)
    return 0;
  int r = snprintf(buf, n, "%*d", w, 7);
  __VERIFIER_assert(r == (w ? w : 1) && buf[r - 1] == '7' && buf[r] == 0);
}
