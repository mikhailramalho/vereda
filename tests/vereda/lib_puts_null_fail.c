// puts on a pointer that may be null fails where it is null.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 12  dereference failure: NULL pointer$
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  const char *s = __VERIFIER_nondet_int() ? "hello" : 0;
  return puts(s) < 0;
}
