// RUN: -m32 --unwind 16
// RUN: -m64 --unwind 16
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);
int a[24];
int main(void) {
  for (unsigned i = 0; i < 12; ++i) {
    a[23 - i] = 1;
    a[i] = a[22];
  }
  __VERIFIER_assert(a[5] == 0);
}
