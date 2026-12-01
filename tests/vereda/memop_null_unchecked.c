// With pointer checks off, memset on a null pointer is not checked.
// RUN: --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  char a[4];
  char *p = __VERIFIER_nondet_int() ? a : 0;
  memset(p, 0, 4);
  return 0;
}
