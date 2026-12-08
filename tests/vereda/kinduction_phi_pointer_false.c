// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// x and y start as integers, but the loop stores pointers into them through
// a phi of their addresses. Following the phi must still see that store, so
// the inductive step never havocs them as pointer-free. The violation needs
// 200 iterations.
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int g[300];
int main(void) {
  unsigned long x = 0, y = 0;
  while (__VERIFIER_nondet_uint()) {
    int **q = (int **)(__VERIFIER_nondet_uint() ? &x : &y);
    __VERIFIER_assert(*q != g + 200);
    *q = *q ? *q + 1 : g;
  }
}
