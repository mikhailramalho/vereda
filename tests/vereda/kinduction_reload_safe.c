// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// EXPECT: Proved by base case \(complete unwinding\) at bound 1
// EXPECT: ^TRUE$
// The counter is read by address, then reloaded after the call.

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
  if (n > 10000 || k > 31)
    return 0;
  result = bit(k);
  for (int i = 0; i < n; i += 2)
    observe(&i);
  return 0;
}
