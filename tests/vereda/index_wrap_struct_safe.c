// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of index_wrap_struct_false: the index stays in the array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct S { int a, b, c; };
int main(void) {
  struct S s[4] = {{5, 5, 5}, {5, 5, 5}, {5, 5, 5}, {5, 5, 5}};
  unsigned long i = __VERIFIER_nondet_uint() ? 3 : 0; /* 3 * 0x5555555555555556 == 2^64 + 2 */
  __VERIFIER_assert(s[i].b == 5);
}
