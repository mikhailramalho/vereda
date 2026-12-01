// With pointer checks off, a memset past its object is not checked.
// RUN: --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[4];
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 8)
    return 0;
  memset(a, 0, n);
  return 0;
}
