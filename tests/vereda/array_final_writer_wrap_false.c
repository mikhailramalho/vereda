// RUN: -m32 --unwind 22
// RUN: -m64 --unwind 22
// EXPECT-NOT: Summarised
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
