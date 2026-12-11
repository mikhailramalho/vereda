// RUN: --incremental-bmc --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: k-induction through recursion
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
unsigned descend(unsigned n) {
  unsigned result;
  if (n == 0) return 0;
  if (n & 1) {
    if (n == 1) result = 0;
    else result = descend(n - 1);
  } else {
    result = descend(n - 2);
  }
  return result;
}
int main(void) {
  __VERIFIER_assert(descend(__VERIFIER_nondet_uint()) == 0);
  return 0;
}
