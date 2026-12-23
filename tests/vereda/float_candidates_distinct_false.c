// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Candidate input vector may reach the error; checking it$
// EXPECT: ^VERIFICATION FAILED$
// Equal substitutions cannot satisfy both input constraints. The escaped
// array keeps the inputs in separate slots until the comparisons.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);
extern void abort(void);

__attribute__((noinline)) static void check(float *v) {
  if (v[0] < v[1])
    reach_error();
}

int main(void) {
  float v[2];
  v[0] = __VERIFIER_nondet_float();
  v[1] = __VERIFIER_nondet_float();
  if (!(v[0] >= -2.0f && v[0] <= -1.0f))
    abort();
  if (!(v[1] >= 3.0f && v[1] <= 4.0f))
    abort();
  check(v);
}
