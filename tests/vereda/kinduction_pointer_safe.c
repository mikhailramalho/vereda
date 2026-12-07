// RUN: -m32 --k-induction --max-k-step 2 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: a loop transition with a pointer phi
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0};
  int *p = a;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(*p == 0);
    p = p == a ? a + 1 : a;
  }
}
