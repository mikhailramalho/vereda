// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A byte count above PTRDIFF_MAX that fits size_t still ends the path: the
// native stack overflows instead of running on (#1825).
extern unsigned long __VERIFIER_nondet_ulong(void);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (n > (unsigned long)-1 / 4)
    return 0;
  volatile int v[n];
  if (n)
    v[n - 1] = 1;
  return 0;
}
