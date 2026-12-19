// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\[INFO\] Candidate input -2 may reach the error; checking it$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The struct's initialiser makes IR preparation add uninitialised stand-ins,
// a pointer among them; they are not inputs and keep the probe on.
#include <stdlib.h>
#ifdef NATIVE
float __VERIFIER_nondet_float(void) { return -2.0f; }
void __VERIFIER_assume(int c) { if (!c) exit(0); }
#else
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
#endif
void reach_error(void) { exit(1); }
typedef struct { float *data; int n; } tensor;
int main(void) {
  float a[1] = {0.0f};
  tensor t = {&a[0], 1};
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x >= -2.0f && x <= -1.9f);
  t.data[0] = x;
  if (t.data[0] * t.data[0] >= 4.0f) reach_error();
  return 0;
}
