// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Any width, so the length may pass INT_MAX, into no byte or just the terminator.
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char buf[4] = "abc";
  int w = __VERIFIER_nondet_int(), n = __VERIFIER_nondet_int();
  if (n < 0 || n > 1)
    return 0;
  int r = snprintf(buf, n, "%-*dxy", w, 5);
  __VERIFIER_assert(r == -1 || r >= 3);
  __VERIFIER_assert(w < 0 || r == -1 || r == (w ? w : 1) + 2);
  __VERIFIER_assert(buf[0] == (n ? 0 : 'a') && buf[1] == 'b' && buf[2] == 'c');
  __VERIFIER_assert(snprintf(0, 0, "%2d", 5) == 2);
}
