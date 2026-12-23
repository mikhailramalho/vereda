// RUN: -m32 --unwind 14
// RUN: -m64 --unwind 14
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// The extra write skips cell 12, so the tail proof must fail.
extern void __VERIFIER_assert(int);
unsigned a[14];
int main(void) {
  for (unsigned i = 0; i < 12; ++i) {
    a[i] = i;
    if (i == 11) a[13] = 1;
  }
  __VERIFIER_assert(a[13] == 0);
}
