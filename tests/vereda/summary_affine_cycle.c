// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: Unwinding loop
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned a = 1, b = 3;
  // Neither variable has a constant step. Each update needs both old values.
  for (unsigned i = 0; i < 257; ++i) {
    a += b;
    b += a;
  }
  __VERIFIER_assert(a == 4171882711u && b == 2561189698u);
  return 0;
}
