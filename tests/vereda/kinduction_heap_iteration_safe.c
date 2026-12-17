// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 4 --multi-property
// Keep the induction step visible when LLVM folds the store to state.
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Allocation in a callee, freed before the backedge. Issue 1440.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned state;
void step(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p)
    return;
  *p = 7;
  state = *p;
  free(p);
}
int main(void) {
  state = 7;
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 7)
      reach_error();
  }
}
