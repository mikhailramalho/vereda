// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);

unsigned a[28];
int main(void) {
  for (int i = 0; i < 8; ++i) {
    a[3 * i] = 3 * i + 10;
    a[3 * i + 1] = 3 * i + 11;
    a[3 * i + 2] = 3 * i + 12;
    a[24 + (i * i) % 3] = 987;
    __VERIFIER_assert(i != 4);
    if (i == 7) {
      a[24] = 34;
      a[25] = 35;
      a[26] = 36;
      a[27] = 37;
    }
  }
}
