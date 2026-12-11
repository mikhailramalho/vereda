// The callee's vararg context survives a cut before va_start, which executes
// only after its loop has completed at a larger bound.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 10
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 10 -m32
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdarg.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);

static int sum(int n, ...) {
  int count = 0;
  // A nondet m keeps the loop's exit test from folding (#1325); assuming
  // m >= 6 after the loop keeps its trip count.
  int m = __VERIFIER_nondet_int();
  for (int i = 0; i < 6 && i < m; ++i)
    ++count;
  __VERIFIER_assume(m >= 6);
  va_list args;
  va_start(args, n);
  for (int i = 0; i < n; ++i)
    count += va_arg(args, int);
  va_end(args);
  return count;
}

int main(void) {
  __VERIFIER_assert(sum(2, 7, 8) == 21);
}
