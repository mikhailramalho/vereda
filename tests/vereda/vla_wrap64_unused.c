// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A wrapped VLA request that is never accessed is not an invalid access
// (#1825).
extern unsigned long __VERIFIER_nondet_ulong(void);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  volatile int v[n];
  (void)v;
  return 0;
}
