// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: NULL pointer
// EXPECT-NOT: null pointer passed as argument
#include <string.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char a[4] = {0};
  char *p = __VERIFIER_nondet_int() ? a : 0;
  memmove(p, a, 1);
  return 0;
}
