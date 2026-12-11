// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of index_trunc_compound_false: the index stays in the array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  int *p = a;
  long long i = __VERIFIER_nondet_uint() ? 1 : 0;
  p += i;
  __VERIFIER_assert(*p == 5);
}
