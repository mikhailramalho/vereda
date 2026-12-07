// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// The pre-state must keep both objects of the pre-loop choice: without b the
// inductive step would hold. The violation needs 200 iterations.
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[300] = {0};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(p != b + 200);
    p = p == a ? a + 1 : p == a + 1 ? a : p + 1;
  }
}
