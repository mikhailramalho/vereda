// glibc gives %p the sign that + or a space asks for, as it does %d, but
// not on the null pointer's "(nil)". (C leaves both flags undefined with
// %p, so the compiler warns.)
// RUN: --unwind 24
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <string.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char b[64];
  void *p = (void *)0x1234, *null = 0;
  int n = sprintf(b, "[%+p][% p][%+ p][%+9p][% -9p]", p, p, p, p, p);
  __VERIFIER_assert(n == 49 && !strcmp(b, "[+0x1234][ 0x1234][+0x1234][  +0x1234][ 0x1234  ]"));
  n = sprintf(b, "[%+p][% p][% 7p]", null, null, null);
  __VERIFIER_assert(n == 23 && !strcmp(b, "[(nil)][(nil)][  (nil)]"));
  return 0;
}
