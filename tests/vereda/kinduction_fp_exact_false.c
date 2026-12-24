// RUN: --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Inductive step FP abstraction SAT; solving exact step
// EXPECT: Inductive step k = 1 inconclusive
extern int __VERIFIER_nondet_int(void);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assert(int);
// The solver finds x and y one apart; the points that boxes try are not.
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    float x = __VERIFIER_nondet_float();
    if (!(x >= 1.0f && x <= 10.0f)) continue;
    float y = __VERIFIER_nondet_float();
    if (!(y - x == 1.0f)) continue;
    __VERIFIER_assert(i < 2 || x * 2.0f <= 0.0f);
    __VERIFIER_assert(x / 2.0f <= 5.0f);
    double wide = (double)x;
    __VERIFIER_assert((float)wide <= 10.0f);
    __VERIFIER_assert((int)wide <= 10);
    __VERIFIER_assert((unsigned)wide <= 10u);
    int n = __VERIFIER_nondet_int();
    if (n < -10 || n > 10) continue;
    __VERIFIER_assert((float)n <= 10.0f);
    __VERIFIER_assert((double)(unsigned)(n + 10) <= 20.0);
  }
}
