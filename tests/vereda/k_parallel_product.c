// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction-parallel --max-k-step 7 --k-step 2 --explicit-state-search=false
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction-parallel --max-k-step 7 --k-step 2 --explicit-state-search=false
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$

#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { abort(); }

int main(void) {
  // The concrete counter hits a factor on the sixth visit. From a
  // havoced header the step has to find factors of a large semiprime.
  unsigned x = 1000000007u - 5;
  while (__VERIFIER_nondet_int()) {
    if (x > 1 && (1000000007ULL * 1000000009ULL) % x == 0)
      reach_error();
    ++x;
  }
  return 0;
}
