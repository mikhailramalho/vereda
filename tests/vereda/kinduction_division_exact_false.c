// RUN: --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Resuming inductive step at bound 2
// EXPECT: Inductive step division abstraction SAT; solving exact step
extern int __VERIFIER_nondet_int(void);
extern long long __VERIFIER_nondet_longlong(void);
extern void __VERIFIER_assert(int);
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    int x = __VERIFIER_nondet_int();
    if (x < -100 || x > 100) continue;
    int d = __VERIFIER_nondet_int();
    if (d < 2 || d > 10) continue;
    __VERIFIER_assert(i < 2 || x / d <= 0);
    __VERIFIER_assert(x % d < d);
    long long w = __VERIFIER_nondet_longlong();
    long long v = __VERIFIER_nondet_longlong();
    if (w < -100 || w > 100 || v < 2 || v > 10) continue;
    __VERIFIER_assert(w / v <= 50);
    __VERIFIER_assert(w % v < v);
    __VERIFIER_assert((unsigned long long)(w + 100) / (unsigned long long)v <= 100);
    __VERIFIER_assert((unsigned long long)(w + 100) % (unsigned long long)v <
                      (unsigned long long)v);
    __VERIFIER_assert((unsigned)(x + 100) / (unsigned)d <= 100);
    __VERIFIER_assert((unsigned)(x + 100) % (unsigned)d < (unsigned)d);
  }
}
