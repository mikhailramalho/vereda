// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The inductive step havocs p at the loop header: its object is a chain of
// the object ids then, ending in the integer provenance tag. The heap
// objects, made after the loop, are observed by their order, so comparing p
// with h asks whether p may point into an observed object; the tag in p's
// candidates once indexed past the object table there.
#include <stdint.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int a, *p = 0, *arr[2] = {0, &a};
  while (__VERIFIER_nondet_int())
    p = arr[__VERIFIER_nondet_int() & 1];
  int *h = malloc(sizeof(int)), *g = malloc(sizeof(int));
  if ((uintptr_t)h < (uintptr_t)g && h && p == h)
    reach_error();
  return 0;
}
