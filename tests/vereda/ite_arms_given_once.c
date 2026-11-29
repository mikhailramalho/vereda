// An ite's arms are simplified under its condition once: rebuilding the
// ite with the simplified arms simplified them again, and on these sums
// (zero_sum5 from sv-benchmarks) never stopped, until the stack ran out.
// RUN: -m32 --max-k-step 7 --dump-smt-only
// EXPECT: Stopped at bound 7
extern short __VERIFIER_nondet_short(void);
void reach_error(void) {}
short SIZE;
int main() {
  SIZE = __VERIFIER_nondet_short();
  if (SIZE > 1) {
    int i;
    short a[SIZE];
    long long sum = 0;
    for (i = 0; i < SIZE; i++)
      a[i] = __VERIFIER_nondet_short();
    for (int k = 0; k < 5; k++) {
      for (i = 0; i < SIZE; i++)
        sum = sum + a[i];
      for (i = 0; i < SIZE; i++)
        sum = sum - a[i];
    }
    if (sum != 0)
      reach_error();
  }
  return 0;
}
