// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT-NOT: Inductive step unavailable
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assume(int);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned state = 7;
  unsigned tick = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    *p = 7;
    unsigned input = __VERIFIER_nondet_uint();
    __VERIFIER_assume(input == 1);
    *p = input + 6;
    if (state != 7) reach_error();
    state = *p;
    tick = (tick + 1) % 8;
    free(p);
  }
  return 0;
}
