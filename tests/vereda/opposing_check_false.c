// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
int a[512];
int main(void) {
  for (int i = 0; i < 256; ++i) {
    a[i] = i;
    __VERIFIER_assert(i != 170);
    a[511 - i] = -i;
  }
}
