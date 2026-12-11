// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of index_wrap_field_false: the index stays in the array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct S { int n; int f[4]; };
int main(void) {
  struct S s = {0, {5, 5, 5, 5}};
  unsigned long i = __VERIFIER_nondet_uint() ? 3 : 0;
  __VERIFIER_assert(s.f[i] == 5);
}
