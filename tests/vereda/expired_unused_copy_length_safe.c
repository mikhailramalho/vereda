// RUN: --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The unused copy of a length known only at run time reads a live local.
#include <string.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int *q, r;
  {
    int l = 1;
    q = &l;
    int n = __VERIFIER_nondet_int();
    if (n < 0 || n > 4)
      return 0;
    memmove(&r, q, n);
  }
  return 0;
}
