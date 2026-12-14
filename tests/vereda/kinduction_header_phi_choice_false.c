// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[run\.assertion\.[0-9]+\].*__VERIFIER_assert
// Keeping only the entry pointer resets visits on every induction step.
// In the real loop p can stay at second for two consecutive iterations.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
__attribute__((noinline)) static void run(int *first, int *second) {
  int *p = first;
  unsigned visits = 0;
  while (__VERIFIER_nondet_uint()) {
    visits = p == second ? visits + 1 : 0;
    __VERIFIER_assert(visits < 2);
    if (__VERIFIER_nondet_uint()) p = second;
  }
}
int main(void) {
  int a, b;
  run(&a, &b);
}
