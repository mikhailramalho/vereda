// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer into the array moved back to its start does not wrap.
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  long i = __VERIFIER_nondet_long();
  __VERIFIER_assume(i >= 0 && i <= 4);
  int *p = a + i;
  __VERIFIER_assert(p[-i] == 5);
}
