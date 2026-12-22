// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction
// EXPECT: ^FALSE_OVERFLOW$
// The caller reads the helper's final memory to check the shift.
// The trailing unsigned loop can be cut only after that check.

extern unsigned __VERIFIER_nondet_uint(void);
static volatile unsigned exponent, result;

__attribute__((noinline)) static void grow(unsigned count) {
  for (unsigned i = 0; i < count; ++i)
    ++exponent;
}

int main(void) {
  unsigned count = __VERIFIER_nondet_uint();
  if (count > 32)
    return 0;
  grow(count);
  result = 1u << exponent;
  for (unsigned i = 0; i < count; ++i)
    result += i;
  return 0;
}
