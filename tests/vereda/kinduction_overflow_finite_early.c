// A large finite certificate must not bypass an untried induction proof.
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: Deferring inductive step
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 1);
  for (unsigned i = 0; i < (unsigned)n; ++i)
    __VERIFIER_assume(i < (unsigned)n);
  __VERIFIER_assume(n - 1 >= 0);
  return 0;
}
