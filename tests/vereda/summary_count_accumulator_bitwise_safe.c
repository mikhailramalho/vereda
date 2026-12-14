// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion loop
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: Unwinding loop
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long s = 7, q = -4UL;
  unsigned long t = 0, u = 0, tag = __VERIFIER_nondet_ulong() & 3;
  // q stays even through both loop headers, including when it wraps.
  for (unsigned long i = 0; i < 1000; ++i)
    for (unsigned long j = 0; j < 9; ++j) {
      s += (q << 1) | 3;
      t += 2 * q + 1;
      u += (q << 1) | tag;
      q += 2;
    }
  unsigned long k = 1000 * 9;
  __VERIFIER_assert(s == 7 + k * (2 * k - 7) && t == k * (2 * k - 9) &&
                    u == k * (2 * k - 10 + tag));
  return 0;
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict FAILED
