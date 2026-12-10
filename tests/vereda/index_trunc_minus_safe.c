// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of index_trunc_minus_false: the index stays in the array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  int *p = a + 3;
  long long i = __VERIFIER_nondet_uint() ? 2 : 0;
  __VERIFIER_assert(*(p - i) == 5);
}
