// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\[INFO\] Candidate input .* may reach the error; checking it$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
#ifdef NATIVE
float __VERIFIER_nondet_float(void) { return -0.0f; }
void __VERIFIER_assume(int c) { if (!c) exit(0); }
#else
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
#endif
void reach_error(void) { exit(1); }
int main(void) {
  float x = __VERIFIER_nondet_float();
  if (x == 0.0f && __builtin_signbit(x)) reach_error();
  return 0;
}
