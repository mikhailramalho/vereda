// The bound cuts a loop inside a recursive callee. After the call returns,
// the caller reads values it bound before the cut, which the callee's frame
// rebound, against values bound after it, through a helper both frames call.
// --no-incremental-bmc gives the same verdict.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8 -DDEPTH=2
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 8 --incremental-solver
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  __VERIFIER_assert(before == 2 * depth + n);
  __VERIFIER_assert(r == (4 + depth) * n + depth * (depth - 1));
  __VERIFIER_assert(after == 2 * r);
  return r + before;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n < 6);
  __VERIFIER_assert(f(DEPTH, n) == (5 + DEPTH) * n + DEPTH * (DEPTH + 1));
}
