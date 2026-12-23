// RUN: -m32 --unwind 14
// RUN: -m64 --unwind 14
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// The last iteration also finishes the extra cell at the end.
extern void __VERIFIER_assert(int);
unsigned a[13];
int main(void) {
  for (unsigned i = 0; i < 12; ++i) {
    a[i] = i;
    if (i == 11) a[12] = 1;
  }
  __VERIFIER_assert(a[12] == 0);
}
