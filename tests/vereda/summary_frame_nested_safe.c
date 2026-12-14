// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A bounded callee reads the same element repeatedly. A conditional
// second write must retain the first write when its guard is false.
extern void __VERIFIER_assert(int);
unsigned a[12];
__attribute__((noinline)) void update(unsigned *p, unsigned i) {
  unsigned v = i;
  for (unsigned j = 0; j < 3; ++j)
    v += p[i] + j;
  p[i] = v;
  if (i & 1) p[i] = v + 7;
}
int main(void) {
  for (unsigned i = 0; i < 12; ++i)
    update(a, i);
  __VERIFIER_assert(a[10] == 13 && a[11] == 21);
}
