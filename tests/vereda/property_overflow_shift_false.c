// RUN: --property-file %S/properties/no-overflow.prp
// RUN: -m32 --property-file %S/properties/no-overflow.prp
// EXPECT: ^FALSE_OVERFLOW$
// no-overflow counts a left shift of an int into its sign bit (C17 6.5.7p4),
// as SV-COMP's byte_add tasks do: an unsigned char promoted to int above
// 127, shifted by 24 (#664).
extern unsigned char __VERIFIER_nondet_uchar(void);

int main(void) {
  unsigned char c = __VERIFIER_nondet_uchar();
  unsigned r = c << 24U;
  return r == 0;
}
