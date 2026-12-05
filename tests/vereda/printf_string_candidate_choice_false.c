// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: array bounds violated
// A NUL in another candidate object must not validate the chosen string.
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char bad[2] = {'x', 'x'}, good[2] = {0, 0};
  char *p = __VERIFIER_nondet_int() ? bad : good;
  printf("%s", p);
}
