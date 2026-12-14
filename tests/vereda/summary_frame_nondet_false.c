// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: FAILED +\[main\.assertion\.1\]
// A single shared nondet value would incorrectly prove the assertion.
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[12];
__attribute__((noinline)) void set(unsigned *p, unsigned i) {
  p[i] = __VERIFIER_nondet_uint();
}
int main(void) {
  for (unsigned i = 0; i < 12; ++i)
    set(a, i);
  __VERIFIER_assert(a[0] == a[11]);
}
