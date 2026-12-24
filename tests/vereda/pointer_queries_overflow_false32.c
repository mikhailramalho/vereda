// RUN: -m32 --property no-overflow
// EXPECT: ^VERIFICATION FAILED$
// The end of an empty block outlives the pass that settles overflow checks.
#include <stddef.h>
#include <stdlib.h>
int __VERIFIER_is_allocated(const void *, size_t);
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
void reach_error(void);
int main(void) {
  int *q = 0;
  int n = 2147483647;
  {
    int l;
    q = &l;
  }
  if (!__VERIFIER_is_allocated(q, 4))
    n = n + __VERIFIER_nondet_int();
}
