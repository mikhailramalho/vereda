// RUN: -m32 --unwind 10
// RUN: -m64 --unwind 10
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);

unsigned a[19];
int main(void) {
  for (int i = 7; i >= 0; --i) {
    a[2 * i + 3] = 2 * i + 13;
    a[2 * i + 4] = 2 * i + 14;
    // Squares modulo three never touch cell two.
    a[(i * i) % 3] = 987;
    if (!i) {
      a[0] = 10;
      a[1] = 11;
    }
  }
  __VERIFIER_assert(a[2] == 12);
}
