// RUN: -m32 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A variable-length array is allocated in full within its block, and more
// than its size never is.
#include <stddef.h>
#include <stdlib.h>
int __VERIFIER_is_allocated(const void *, size_t);
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
void reach_error(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n > 0 && n < 4);
  int *q = 0;
  {
    int l[n];
    l[0] = 1;
    q = l;
    if (!__VERIFIER_is_allocated(q, 4 * n))
      reach_error();
  }
  if (__VERIFIER_is_allocated(q, 4 * n + 1))
    reach_error();
}
