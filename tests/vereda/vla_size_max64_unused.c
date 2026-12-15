// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// An oversized VLA that is never accessed is not an invalid access (#1825).
extern unsigned long __VERIFIER_nondet_ulong(void);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (n != 0x3FFFFFFFFFFFFFFFUL)
    return 0;
  volatile int v[n];
  (void)v;
  return 0;
}
