// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// 2^62 ints wrap the 64-bit byte count to zero; the store lands past the
// storage reserved, which native code with ASan reports (#1825).
extern unsigned long __VERIFIER_nondet_ulong(void);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (n != 1UL << 62)
    return 0;
  volatile int v[n];
  v[0] = 1;
  return 0;
}
