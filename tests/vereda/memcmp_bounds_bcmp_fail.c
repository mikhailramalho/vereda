// memcmp(...) == 0 becomes bcmp in clang; its length is checked as
// memcmp's, against the first operand here.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.memcmp-out-of-bounds\.1\]  line 17  dereference failure: memcmp length exceeds object bounds$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[4] = "abc", b[8] = "abcdefg";
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 8)
    return 0;
  int same = 0;
  if (memcmp(a, b, n) == 0)
    same = 1;
  return same;
}
