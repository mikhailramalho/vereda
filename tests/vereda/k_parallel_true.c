// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7 --k-step 2 --explicit-state-search=false
// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction-parallel --max-k-step 7 --k-step 2 --explicit-state-search=false
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7 --k-step 2 --explicit-state-search=false
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction-parallel --max-k-step 7 --k-step 2 --explicit-state-search=false
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$

#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }

int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int()) {
    if (i & 1)
      reach_error();
    i += 2;
  }
  return 0;
}
