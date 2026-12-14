// From #1759
// The count wraps after six iterations. Extending its coefficients would lose the wrap.
// RUN: -m32 --unwind 13
// RUN: -m64 --unwind 13
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*__VERIFIER_assert
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n == 12);
  unsigned s = 0;
  for (unsigned i = 0; i < n; ++i)
    for (unsigned j = 0; j < (unsigned short)(65530 + i); ++j)
      s += j;
  __VERIFIER_assert(!(s == 4293394508U));
}
