// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// Null and the array are both pre-state objects: without the array the
// inductive step would hold. The violation needs 200 iterations.
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char a[300] = {0};
  char *p = __VERIFIER_nondet_uint() ? a : 0;
  while (__VERIFIER_nondet_uint()) {
    if (p)
      __VERIFIER_assert(p != a + 200);
    p = p == a + 250 ? 0 : p ? p + 1 : a;
  }
}
