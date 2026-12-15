// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// The byte count SIZE_MAX - 3 fits size_t but exceeds PTRDIFF_MAX; the stack
// pointer wraps and the store lands outside the array, which native code
// with ASan reports (#1825).
extern unsigned long __VERIFIER_nondet_ulong(void);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (n != 0x3FFFFFFFFFFFFFFFUL)
    return 0;
  volatile int v[n];
  v[0] = 1;
  return 0;
}
