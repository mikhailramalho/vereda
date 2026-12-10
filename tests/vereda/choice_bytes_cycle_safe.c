// RUN: -m64 --unwind 2 --no-unwinding-assertions
// RUN: -m64 --unwind 3 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// p is a, a + 1 or b, all zero. From the second iteration p is a choice of
// two constant pointers whose later bytes read the arrays, which did not hold
// a's bytes yet (#1079).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[3] = {0, 0, 0};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(*p == 0);
    p = p == a ? a + 1 : p == a + 1 ? a : b;
  }
}
