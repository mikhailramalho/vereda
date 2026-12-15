// RUN: -m32 --unwind 20
// RUN: -m64 --unwind 20
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
#include <stdio.h>
#include <limits.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char b[16];
  __VERIFIER_assert(snprintf(NULL, 0, "%d", INT_MIN) == 11);
  __VERIFIER_assert(snprintf(b, 1, "%d", INT_MIN) == 11 && b[0] == 0);
  __VERIFIER_assert(snprintf(b, 4, "%d", INT_MIN) == 11 &&
                    b[0] == '-' && b[1] == '2' && b[2] == '1' && b[3] == 0);
  __VERIFIER_assert(snprintf(b, sizeof b, "%d", INT_MIN) == 11);
  int x = 42;
  __VERIFIER_assert(sscanf(b, "%d", &x) == 1 && x == INT_MIN);
  x = 42;
  __VERIFIER_assert(sscanf(" \t\r\n", "%d", &x) == EOF && x == 42);
  __VERIFIER_assert(sscanf("+", "%d", &x) == 0 && x == 42);
  __VERIFIER_assert(sscanf("-x", "%d", &x) == 0 && x == 42);
  __VERIFIER_assert(sscanf("x12", "%d", &x) == 0 && x == 42);
  __VERIFIER_assert(sscanf(" -2147483648!", "%d", &x) == 1 && x == INT_MIN);
  __VERIFIER_assert(sscanf("+2147483647rest", "%d", &x) == 1 && x == INT_MAX);
  __VERIFIER_assert(sscanf("-0000", "%d", &x) == 1 && x == 0);
  __VERIFIER_assert(sscanf("00123 9", "%d", &x) == 1 && x == 123);
}
