// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of index_trunc_int128_false: the index stays in the array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {5, 5, 5, 5};
  __int128 i = __VERIFIER_nondet_uint() ? 1 : 0;
  __VERIFIER_assert(a[i] == 5);
}
