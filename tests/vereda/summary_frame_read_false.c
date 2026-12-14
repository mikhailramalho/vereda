// RUN: -m32 --unwind 14
// RUN: -m64 --unwind 14
// EXPECT-NOT: Summarised
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
// The neighboring byte matters only to a check. No store uses it.
extern void __VERIFIER_assert(int);
unsigned a[12];
__attribute__((noinline)) void update(unsigned *p, unsigned i) {
  if (i) __VERIFIER_assert(((unsigned char *)p)[4 * i - 1] == 0);
  p[i] = ~0u;
}
int main(void) {
  for (unsigned i = 0; i < 12; ++i)
    update(a, i);
}
