// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);
int a[600];
int main(void) {
  for (int i = 0; i < 300; i++) {
    a[2 * i] = 2;
    a[2 * i + 1] = i;
    __VERIFIER_assert(i != 197);
  }
}
