// RUN: -m32 --no-summarize-array-loops --unwind 9
// RUN: -m64 --no-summarize-array-loops --unwind 9
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);

// Keep the two subtractions in separate calls until the walk.
__attribute__((noinline)) static unsigned long encode(unsigned long x, unsigned long key) {
  return key - x;
}

int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    unsigned long a = __VERIFIER_nondet_ulong();
    unsigned long b = __VERIFIER_nondet_ulong();
    unsigned long key = __VERIFIER_nondet_ulong();
    __VERIFIER_assert((encode(a, key) == encode(b, key)) == (a == b));
  }
}
