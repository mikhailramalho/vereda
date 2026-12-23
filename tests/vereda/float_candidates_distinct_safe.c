// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// A candidate does not justify a path through a later overwrite.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  volatile float v[2];
  v[0] = __VERIFIER_nondet_float();
  v[1] = __VERIFIER_nondet_float();
  v[0] = 0;
  if (v[0] == -2 && v[1] == 3)
    reach_error();
}
