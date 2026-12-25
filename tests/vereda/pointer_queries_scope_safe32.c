// RUN: -m32 --property unreach-call --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The answer follows the end of a block and a free also where no check of
// accesses does.
#include <stddef.h>
#include <stdlib.h>
int __VERIFIER_is_allocated(const void *, size_t);
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
void reach_error(void);
int *keep;
int main(void) {
  int *q = 0;
  for (int i = 0; i < 1; i++) {
    int l = i;
    q = &l;
    *q = 1;
  }
  if (__VERIFIER_is_allocated(q, 4))
    reach_error();
  {
    int l = 1;
    keep = &l;
    *keep = 2;
  }
  if (__VERIFIER_is_allocated(keep, 4))
    reach_error();
  int *h = malloc(4);
  if (!h)
    return 0;
  if (!__VERIFIER_is_allocated(h, 4) || __VERIFIER_is_allocated(h, 5))
    reach_error();
  free(h);
  if (__VERIFIER_is_allocated(h, 4))
    reach_error();
}
