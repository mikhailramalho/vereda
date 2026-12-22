// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// An indirect call can reach a shift even after a check on another path.

extern unsigned __VERIFIER_nondet_uint(void);
static volatile unsigned saved;

__attribute__((noinline)) static unsigned bit(unsigned n) {
  return 1u << n;
}

static unsigned (*volatile callback)(unsigned);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 32)
    saved = bit(n);
  callback = bit;
  if (n == 33)
    saved = callback(n);
  for (unsigned i = 0; i < n; ++i)
    saved += i;
  return 0;
}
