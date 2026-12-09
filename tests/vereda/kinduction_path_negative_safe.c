// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Signed representatives of wrapping deltas need different bit widths.
// Both paths must survive matrix deduplication before integer elimination.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned a = 4, b = 7, i = 2;
  unsigned limit = __VERIFIER_nondet_uint() & 1023;
  while (i < limit) {
    if (__VERIFIER_nondet_uint() & 1) {
      a -= 1;
      b += 2;
    } else {
      a += 3;
      b -= 2;
    }
    ++i;
  }
  __VERIFIER_assert(a + b == i + 9);
  return 0;
}
