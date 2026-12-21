// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\[PROGRESS\] Checking bound k = 1$
// EXPECT-NOT: (?s)Walking main.*Walking main.*Walking main
// Fixed integers are zero, so a single probe skips the floating input.
// The symbolic walk must still explore the nonzero branch.
extern int __VERIFIER_nondet_int(void);
extern double __VERIFIER_nondet_double(void);
extern void reach_error(void);

int main(void) {
  if (__VERIFIER_nondet_int() && __VERIFIER_nondet_double() == 3.0)
    reach_error();
  return 0;
}
