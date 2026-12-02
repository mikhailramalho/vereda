// Cross the known-byte limit with two interleaved objects, then read both.
// RUN: --no-summarize-array-loops --no-incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int);
#define N 140000
unsigned a[N], b[N];
volatile unsigned sink;
int main(void) {
  for (unsigned i = 0; i < N; ++i) {
    a[i] = 3 * i;
    b[i] = 7 * i;
  }
  for (unsigned i = 0; i < N; ++i)
    sink = a[i] + b[i];
  __VERIFIER_assert(sink == 10 * (N - 1));
}
