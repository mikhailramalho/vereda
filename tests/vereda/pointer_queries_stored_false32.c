// RUN: -m32 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// The same for a local whose address a global keeps.
#include <stddef.h>
#include <stdlib.h>
int __VERIFIER_is_allocated(const void *, size_t);
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
void reach_error(void);
int *keep;
int main(void) {
  {
    int l = 1;
    keep = &l;
    *keep = 2;
  }
  if (!__VERIFIER_is_allocated(keep, 4))
    reach_error();
}
