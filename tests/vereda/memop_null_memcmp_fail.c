// memcmp(...) == 0 becomes bcmp in clang; a second operand that may be
// null fails, worded as ESBMC's check on memcmp.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 16  dereference failure: NULL pointer on memcmp$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  char a[4] = {1, 2, 3, 4}, b[4] = {1, 2, 3, 4};
  char *q = b;
  if (__VERIFIER_nondet_int())
    q = 0;
  if (memcmp(a, q, 4) == 0)
    return 1;
  return 0;
}
