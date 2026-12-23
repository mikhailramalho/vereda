// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern void __VERIFIER_assert(int);
int a[512];
int main(void) {
  for (int i = 0; i < 511; ++i) {
    a[i + 1] = -1;
    __VERIFIER_assert(i != 27);
    a[i] = i;
  }
}
