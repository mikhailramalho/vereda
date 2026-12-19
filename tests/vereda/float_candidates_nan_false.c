// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\[INFO\] Candidate input .* may reach the error; checking it$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
#ifdef NATIVE
double __VERIFIER_nondet_double(void) { return __builtin_nan(""); }
void __VERIFIER_assume(int c) { if (!c) exit(0); }
#else
extern double __VERIFIER_nondet_double();
extern void __VERIFIER_assume(int);
#endif
void reach_error(void) { exit(1); }
int main(void) {
  double x = __VERIFIER_nondet_double();
  if (x != x) reach_error();
  return 0;
}
