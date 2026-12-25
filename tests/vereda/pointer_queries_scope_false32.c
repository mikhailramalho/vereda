// RUN: -m32 --property unreach-call --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// A local whose block ended is not allocated, also where no check of accesses
// follows its end.
#include <stddef.h>
#include <stdlib.h>
int __VERIFIER_is_allocated(const void *, size_t);
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
void reach_error(void);
int main(void) {
  int *q = 0;
  for (int i = 0; i < 1; i++) {
    int l = i;
    q = &l;
    *q = 1;
  }
  if (!__VERIFIER_is_allocated(q, 4))
    reach_error();
}
