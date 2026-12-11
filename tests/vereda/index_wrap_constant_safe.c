// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of index_wrap_constant_false: the index stays in the array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int g[4] = {5, 5, 5, 5};
int main(void) {
  int a[4] = {5, 5, 5, 5};
  if (__VERIFIER_nondet_uint())
    __VERIFIER_assert(a[1] == 5);
  else
    __VERIFIER_assert(g[1] == 5);
}
