// memmove from a pointer that may be null fails on the source only, for a
// length that is never 0.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.\d\]  line 19  dereference failure: NULL pointer on SRC$
// EXPECT-NOT: NULL pointer on DST
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[4], s[4] = {1, 2, 3, 4};
  char *q = __VERIFIER_nondet_int() ? s : 0;
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 1 || n > 4)
    return 0;
  memmove(a, q, n);
  return 0;
}
