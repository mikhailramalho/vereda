// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A symbolic aligned range preserves both surrounding elements and other objects.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_nondet_memory(void *, __SIZE_TYPE__);
int main(void) {
  unsigned a[1024] = {0};
  unsigned other[1024] = {0};
  a[0] = 11;
  a[1023] = 22;
  other[0] = 33;
  other[1023] = 44;
  unsigned *p = __VERIFIER_nondet_uint() ? a : other;
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 256 && n <= 1022);
  __VERIFIER_nondet_memory(p + 1, (__SIZE_TYPE__)n * sizeof(a[0]));
  __VERIFIER_assert(a[0] == 11 && a[1023] == 22 && other[0] == 33 && other[1023] == 44);
  unsigned j = __VERIFIER_nondet_uint();
  __VERIFIER_assume(j >= 1 && j <= n);
  unsigned x = p[j];
  __VERIFIER_assert(x == p[j]);
  return 0;
}
