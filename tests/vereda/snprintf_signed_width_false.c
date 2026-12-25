// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// The ninth byte of a left-justified field, reached only by w == -9, is a space.
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
char buf[32768];
int main(void) {
  int w = __VERIFIER_nondet_int();
  if (w < -9 || w > 9)
    return 0;
  int r = snprintf(buf, sizeof buf, "%*d%.*d", w, 5, w, 7);
  __VERIFIER_assert(w >= 0 || r != 10 || buf[8] != ' ');
}
