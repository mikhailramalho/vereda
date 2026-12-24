// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_assert(int);

unsigned a[80];
int main(void) {
  for (unsigned i = 0; i < 20; ++i) {
    a[2 * (i % 8)] = i;
    a[32 + 2 * i] = i;
  }
  __VERIFIER_assert(a[0] != 16);
}
