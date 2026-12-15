// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// A positioned %d stores the full integer read from the source.
#include <stdio.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char s[8] = "65536";
  int x = 0;
  sscanf(s, "%1$d", &x);
  __VERIFIER_assert(x < 65536);
  return 0;
}
