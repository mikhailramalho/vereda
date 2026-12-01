// RUN: --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: bounds violated
// %s stops at the string's NUL, and a precision stops it before the end of
// an array with no NUL (C17 7.21.6.1p8), so neither reads past (#449).
#include <stdio.h>
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char d[16], a[3], b[3] = {'x', 'y', 'z'};
  a[0] = __VERIFIER_nondet_char();
  a[1] = 'y';
  a[2] = 0;
  sprintf(d, "<%s>", a);
  sprintf(d, "<%.3s>", b);
  return 0;
}
