// RUN: -m32 --incremental-bmc --unlimited-k-steps --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --unlimited-k-steps --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Candidate input 0 may reach the error; checking it$
// EXPECT: ^VERIFICATION FAILED$
// Each iteration produces distinct constant float bits across the back edge.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  float x = __VERIFIER_nondet_float();
  for (int i = 0; i < 1800; ++i)
    x += 1.0f;
  if (x == 1800.0f)
    reach_error();
}
