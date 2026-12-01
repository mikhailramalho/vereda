// RUN: --multi-property
// EXPECT: FAILED +\[main\.array-bounds-violated\.1\]  line 13
// EXPECT: ^VERIFICATION FAILED$
// sprintf's %s of an array with no NUL in it reads past the array (#449):
// here only when the nondet a[1] is not 0.
#include <stdio.h>
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char a[3], d[16];
  a[0] = 'x';
  a[1] = __VERIFIER_nondet_char();
  a[2] = 'z';
  sprintf(d, "<%s>", a);
  return 0;
}
