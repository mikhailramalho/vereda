// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n > 0)
    return 0;
  int k = n, i = 0;
  while (i < n) {
    --k;
    i += 2;
  }
  __VERIFIER_assert(i == 0 && k == n);
}
