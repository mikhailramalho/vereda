// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);

unsigned a[64];
int main(void) {
  for (unsigned i = 0; i < 20; ++i) {
    a[38] = 17;
    __VERIFIER_assert(i != 7);
    a[2 * i] = i;
  }
}
