// Checks inside the nest still prevent skipping its iterations wholesale.
// RUN: --unwind 2
// EXPECT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint(), s = 0;
  __VERIFIER_assume(n >= 5 && n <= 10 && m >= 5 && m <= 10);
  for (unsigned i = 0; i < n; ++i)
    for (unsigned j = 0; j < m; ++j) {
      ++s;
      __VERIFIER_assert(i < 2);
    }
  __VERIFIER_assert(s == n * m);
}
