// RUN: -m32 --k-induction
// RUN: -m64 --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
char buf[64];
int main(void) {
  while (__VERIFIER_nondet_int()) {
    int w = __VERIFIER_nondet_int();
    if (w < 0 || w > 9)
      continue;
    int r = snprintf(buf, sizeof buf, "<%*d>", w, 42);
    __VERIFIER_assert(r >= 4 && r <= 11);
    __VERIFIER_assert(buf[0] == '<' && buf[r - 2] == '2' && buf[r - 1] == '>' && buf[r] == 0);
  }
}
