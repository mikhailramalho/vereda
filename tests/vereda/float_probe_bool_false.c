// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL

// Reduced from the AWS hash-table harness: numeric probes must preserve
// the Bool sort of nondet_bool, even when they fix integer inputs to zero.
#ifdef NATIVE_TEST
#include <stdlib.h>
float __VERIFIER_nondet_float(void) { return 0.0f; }
_Bool __VERIFIER_nondet_bool(void) { return 1; }
void reach_error(void) { abort(); }
#else
extern float __VERIFIER_nondet_float(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
#endif

int main(void) {
  float f = __VERIFIER_nondet_float();
  _Bool b = __VERIFIER_nondet_bool();
  if (b && f == 0.0f)
    reach_error();
  return 0;
}
