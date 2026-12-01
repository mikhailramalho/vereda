// RUN: --property-file %S/properties/no-overflow.prp
// RUN: -m32 --property-file %S/properties/no-overflow.prp
// EXPECT: ^TRUE$
// The same shift with the byte kept below 128, and the shifts of unsigned
// operands, which wrap by definition, do not overflow (#664).
extern unsigned char __VERIFIER_nondet_uchar(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned char c = __VERIFIER_nondet_uchar();
  unsigned u = __VERIFIER_nondet_uint();
  unsigned r = 0;
  if (c < 128)
    r = c << 24U;
  return (r | (u << 31U) | (1U << 31U)) == 0;
}
