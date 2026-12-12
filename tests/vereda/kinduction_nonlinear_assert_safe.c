// After the initial inconclusive step, finite base progress must precede
// stronger arbitrary-state queries for the cubic identity (#1349).
// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Deferring inductive step while finite base unwinding remains
// EXPECT: Proved by base case \(complete unwinding\) at bound 31
// EXPECT: Deferring nonlinear step obligations at bound 1
// EXPECT-NOT: Solving inductive step k = (3|7|15|31)
// EXPECT-NOT: VERIFICATION FAILED
extern short __VERIFIER_nondet_short(void);
extern void __VERIFIER_assume(int);
int main(void) {
  short k = __VERIFIER_nondet_short();
  __VERIFIER_assume(k >= 0 && k <= 20);
  long long x = 0, y = 0, c = 0;
  while (1) {
    __VERIFIER_assume(6 * x - 2 * y * y * y - 3 * y * y - y == 0);
    if (!(c < k))
      break;
    c = c + 1;
    y = y + 1;
    x = y * y + x;
  }
  return 0;
}
