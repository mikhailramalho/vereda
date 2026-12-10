// The loop keeps a cubic identity that ends the path when it fails. The step
// treats the products as unknown functions, so it is inconclusive at once
// and the base case unwinds the loop (#1349).
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Solving inductive step
// EXPECT-NOT: VERIFICATION FAILED
extern short __VERIFIER_nondet_short(void);
extern void abort(void);
int main(void) {
  short k = __VERIFIER_nondet_short();
  if (k < 0 || k > 2)
    return 0;
  long long x = 0, y = 0, c = 0;
  while (1) {
    if (6 * x - 2 * y * y * y - 3 * y * y - y != 0)
      abort();
    if (!(c < k))
      break;
    c = c + 1;
    y = y + 1;
    x = y * y + x;
  }
  return 0;
}
