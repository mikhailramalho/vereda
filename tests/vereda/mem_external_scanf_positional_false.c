// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// Repeated positions refer to the same destination; both conversions assign.
#include <stdio.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char s[8] = "1 2";
  int x = 0;
  if (sscanf(s, "%1$d %1$d", &x) == 2)
    __VERIFIER_assert(0);
  return 0;
}
