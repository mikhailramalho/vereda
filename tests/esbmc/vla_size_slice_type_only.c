/* array's inner dimension is bound to a local that only the type of
 * array[row][col] reads. The slicer dropped that local's definition, leaving
 * the size unconstrained, so the summation read other elements: a false
 * VERIFICATION FAILED on SV-COMP array-patterns/array12..30 (reduced). */
long n, sum;
int row, col, done;
short idx, fixed_row;
void abort();
void assume(int cond) {
  if (!cond)
    abort();
}
void check(int cond) {
  if (!cond)
  ERROR: abort();
}
int __VERIFIER_nondet_int();
short __VERIFIER_nondet_short();
int main() {
  n = __VERIFIER_nondet_short();
  assume(n > 0);
  int array[n][n];
  for (; row < n; row++) {
    col = 0;
    for (; col < n; col++)
      array[row][col] = 0;
  }
  while (1) {
    idx = __VERIFIER_nondet_short();
    assume(idx >= 0 && idx < n);
    array[fixed_row][idx] = 1;
    done = __VERIFIER_nondet_int();
    if (done)
      break;
  }
  row = 0;
  for (; row < n; row++) {
    col = 0;
    for (; col < n; col++)
      sum = sum + array[row][col];
  }
  check(sum <= n);
}
// Imported from ESBMC regression/esbmc/vla_size_slice_type_only
// RUN: --vla-size-check=false --error-label ERROR --max-k-step 6
// EXPECT-NOT: ^VERIFICATION FAILED$
// Its imported verdict needed ESBMC's bound, and Vereda does not settle it without one within the test timeout: a no-false-alarm test.
// Capped at bound 6 so it does not spend the test timeout climbing incremental BMC's bounds.
