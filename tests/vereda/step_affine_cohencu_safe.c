// RUN: -m32 --no-assertions --ub-signed-overflow-check --k-induction --max-k-step 4
// RUN: -m64 --no-assertions --ub-signed-overflow-check --k-induction --max-k-step 4
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Scoped candidate facts learned at the inductive-step header discharge
// constant-multiplier overflow obligations without expanding affine terms.
extern unsigned short __VERIFIER_nondet_ushort(void);
extern void __VERIFIER_assume(int);

int main(void) {
  short a = (short)__VERIFIER_nondet_ushort();
  __VERIFIER_assume(a >= 0 && a <= 100);

  long long n = 0;
  long long x = 0;
  long long y = 1;
  long long z = 6;

  while (1) {
    __VERIFIER_assume(z == 6 * n + 6);
    __VERIFIER_assume(y == 3 * n * n + 3 * n + 1);
    __VERIFIER_assume(x == n * n * n);
    if (!(n <= a))
      break;
    n = n + 1;
    x = x + y;
    y = y + z;
    z = z + 6;
  }

  return (int)(z - (6 * n + 6));
}
