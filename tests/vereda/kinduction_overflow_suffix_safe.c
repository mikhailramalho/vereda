// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// EXPECT: Proved by base case \(complete unwinding\) at bound 1
// EXPECT: ^TRUE$
// No later check can observe the trailing unsigned accumulation.

extern unsigned __VERIFIER_nondet_uint(void);
static volatile unsigned saved;

__attribute__((noinline)) static unsigned bit(unsigned n) {
  return 1u << n;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 32)
    saved = bit(n);
  for (unsigned i = 0; i < n; ++i)
    saved += i;
  return 0;
}
