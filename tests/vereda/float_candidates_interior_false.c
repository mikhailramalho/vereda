// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Candidate input vector may reach the error; checking it$
// EXPECT: ^VERIFICATION FAILED$
// Keep both ends and their immediate neighbors away from the error.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  float x = __VERIFIER_nondet_float();
  if (x > 3 && x < 5 && (x - 3) * (5 - x) > 0.5f)
    reach_error();
}
