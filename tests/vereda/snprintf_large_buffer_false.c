// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
char buf[32768];
int main(void) {
  int w = __VERIFIER_nondet_int(), x = __VERIFIER_nondet_int();
  if (w < 0 || w > 9)
    return 0;
  int r = snprintf(buf, sizeof buf, "%*d%-*c%0*d", w, x, w, 'c', w, 7);
  __VERIFIER_assert(r >= 3 && r <= 28);
  __VERIFIER_assert(buf[r - 1] == '7' && buf[r] == 0 && buf[29] == 0);
}
