// RUN: -m32 --unwind 14
// RUN: -m64 --unwind 14
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// The helper writes the extra cell only on the last visit.
extern void __VERIFIER_assert(int);
unsigned a[13];
__attribute__((noinline)) void update(unsigned *p, unsigned i) {
  p[i] = 1;
  if (i == 11) p[i + 1] = 2;
}
int main(void) {
  for (unsigned i = 0; i < 12; ++i)
    update(a, i);
  __VERIFIER_assert(a[12] == 0);
}
