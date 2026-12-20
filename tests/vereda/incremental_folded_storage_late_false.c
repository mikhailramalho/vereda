// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 100001 --folded-term-budget 16
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A spent extension allowance must not hide a later scheduled counterexample.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned chosen = __VERIFIER_nondet_uint(), h = 1;
  for (unsigned i = 0; i < 100000; ++i) {
    h = h * 33u + i;
    if (i == 70000u && chosen == (h & 7u)) reach_error();
  }
  return 0;
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
unsigned __VERIFIER_nondet_uint(void) { return 1u; }
void reach_error(void) { abort(); }
#endif
