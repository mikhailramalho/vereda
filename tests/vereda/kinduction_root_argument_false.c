// RUN: -m32 --k-induction --max-k-step 3 --entry walk
// RUN: -m64 --k-induction --max-k-step 3 --entry walk
// The argument root's pre-state takes any offset; the violation needs 200
// iterations.
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int walk(char *a) {
  char *p = a;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(p != a + 200);
    p = p == a + 250 ? a : p + 1;
  }
  return 0;
}
int main(void) { char a[300]; return walk(a); }
