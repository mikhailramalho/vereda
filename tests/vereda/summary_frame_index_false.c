// RUN: -m32 --unwind 14
// RUN: -m64 --unwind 14
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// The final write misses the array element named by the index.
extern void __VERIFIER_assert(int);
unsigned a[13];
int main(void) {
  for (unsigned i = 0; i < 12; ++i) {
    a[i] = i;
    if (i == 11) a[12] = 1;
  }
  __VERIFIER_assert(a[12] == 0);
}
