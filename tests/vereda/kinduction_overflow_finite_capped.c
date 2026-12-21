// A limited early attempt cannot stand in for the final full query at the
// same capped step depth. The variable divisor keeps the step nonlinear.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 3 --max-inductive-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 3 --max-inductive-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Deferring nonlinear step obligations at bound 1
// EXPECT: Checking bound k = 3[\s\S]*Solving inductive step k = 1
// EXPECT: Proved by k-induction at bound 3
extern void __VERIFIER_assume(int);
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  int value = __VERIFIER_nondet_int();
  __VERIFIER_assume(value == 1);
  for (unsigned i = 0; i < 1000 && __VERIFIER_nondet_uint(); ++i) {
    __VERIFIER_assume(3 / value != 0);
    value = -value;
  }
  return 0;
}
