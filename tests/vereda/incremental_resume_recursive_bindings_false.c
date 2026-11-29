// As incremental_resume_recursive_bindings.c, but the caller's assertion fails
// once the callee's loop runs four times, and only when the values bound
// before and after the cut are right. n stays above every bound tried, so
// each bound looks for the failure with a checkpoint live.
// --no-incremental-bmc gives the same verdict.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8 -DDEPTH=2
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8 --incremental-solver
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^  FAILED +\[f\.assertion\.\d+\]
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
#ifndef DEPTH
#define DEPTH 1
#endif

__attribute__((noinline)) static unsigned twice(unsigned x) { return 2 * x; }

static unsigned f(unsigned depth, unsigned n) {
  unsigned before = twice(depth) + n;
  if (depth == 0) {
    unsigned count = 0;
    for (unsigned i = 0; i < n; ++i)
      count += 2;
    return count + twice(n) + before;
  }
  unsigned r = f(depth - 1, n);
  unsigned after = twice(r);
  __VERIFIER_assert(n < 4 || before != 2 * depth + n ||
                    r != (4 + depth) * n + depth * (depth - 1) || after != 2 * r);
  return r + before;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n < 64);
  f(DEPTH, n);
}
