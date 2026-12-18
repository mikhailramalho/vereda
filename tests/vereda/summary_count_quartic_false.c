// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*__VERIFIER_assert
// EXPECT-NOT: unwinding assertion loop
// EXPECT: Summarised 1 array loop
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long long s = 0;
  for (unsigned i = 0; i < 300; ++i) {
    unsigned long long q = 0;
    for (unsigned j = 0; j < i; ++j) {
      s += q;
      q += j;
    }
  }
  __VERIFIER_assert(s != 330791175ULL);
}
