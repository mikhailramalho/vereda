// RUN: -m32 --k-induction --max-k-step 5 --multi-property
// RUN: -m64 --k-induction --max-k-step 5 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: \[f\.division-by-zero\.2\]
// EXPECT: SUCCESS +\[f\.division-by-zero\.1\]
// EXPECT: Properties: 1 checked, 1 passed, 0 failed, 0 not checked
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int result;
void f(int x) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 3);
  for (unsigned i = 0; i < n; ++i) {
    int d = __VERIFIER_nondet_int();
    __VERIFIER_assume(d >= 0 && d <= 1);
    __VERIFIER_assume(d & 1);
    if (i == 2) result = x / d;
  }
}
int main(void) {
  f(12);
  f(24);
  return 0;
}
