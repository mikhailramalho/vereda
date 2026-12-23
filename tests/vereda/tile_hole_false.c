// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);
int a[60];
int main(void) {
  for (int i = 0; i < 30; i++) {
    a[2 * i] = 2;
    if (i != 17)
      a[2 * i + 1] = 1;
  }
  __VERIFIER_assert(a[35] == 1);
}
