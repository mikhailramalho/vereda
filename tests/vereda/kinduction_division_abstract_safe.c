// RUN: --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Inductive step division abstraction UNSAT
// EXPECT: Proved by k-induction
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned x = (unsigned)__VERIFIER_nondet_int();
  unsigned d = (unsigned)__VERIFIER_nondet_int();
  if (d < 2) return 0;
  unsigned q = 3, r = 0;
  for (unsigned i = 0; i < 100; ++i) {
    __VERIFIER_assert(q == r + 3);
    q += x / d + x % d;
    r += x / d + x % d;
  }
}
