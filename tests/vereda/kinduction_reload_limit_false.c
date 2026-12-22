// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// EXPECT: ^FALSE_OVERFLOW$
// The last allowed counter value plus two overflows.

extern unsigned __VERIFIER_nondet_uint(void);
static volatile unsigned result;

__attribute__((noinline)) static void observe(int *p) {
  result = *(unsigned char *)p;
}

__attribute__((noinline)) static unsigned bit(unsigned k) {
  return 1u << k;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned k = __VERIFIER_nondet_uint();
  if (n > 2147483647u || k > 31)
    return 0;
  result = bit(k);
  for (int i = 2147483646; i < n; i += 2)
    observe(&i);
  return 0;
}
