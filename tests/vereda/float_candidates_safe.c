// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: Candidate input
#include <stdlib.h>
#ifdef NATIVE
float __VERIFIER_nondet_float(void) { return 3.0f; }
void __VERIFIER_assume(int c) { if (!c) exit(0); }
#else
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
#endif
void reach_error(void) { exit(1); }
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x >= 2.9f && x <= 3.0f);
  if (x < 2.0f || x > 4.0f) reach_error();
  return 0;
}
