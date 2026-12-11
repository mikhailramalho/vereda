// RUN: -m32 --ub-signed-overflow-check --k-induction --max-k-step 16
// RUN: -m64 --ub-signed-overflow-check --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Assumed modular affine equalities (y == c, z == 6*n + 6) must keep
// signed overflow predicates exact and still expose a reachable overflow.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);

int main(void) {
  int k = __VERIFIER_nondet_int();
  __VERIFIER_assume(k >= 0 && k <= 10);

  int c = 0;
  int y = 0;
  int n = 0;
  int z = 6;

  while (c < k) {
    int scaled = y * 500000000;
    (void)scaled;
    c = c + 1;
    y = y + 1;
    n = n + 1;
    z = z + 6;
  }
  return z;
}
