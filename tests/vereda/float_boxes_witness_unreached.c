// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --witness -
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: .*j <= 61
// EXPECT-NOT: value: .*i <= 103
// No float squares to exactly 2, so the second loop is never reached and its
// invariant stays out of the witness. That takes the exact product, also after
// boxes have proved the base case.
extern int __VERIFIER_nondet_int(void);
extern float __VERIFIER_nondet_float(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void reach_error(void);
int main(void) {
  float y = __VERIFIER_nondet_float();
  if (!(y >= 1.0f && y <= 2.0f))
    return 0;
  float s = 0;
  unsigned i = 0, j = 0;
  while (__VERIFIER_nondet_int()) {
    if (j >= 60)
      j = 0;
    j += 2;
    float x = __VERIFIER_nondet_uchar() / 255.0f;
    s = s * 0.5f + x * 0.4f;
    if (!(s <= 1.0f))
      reach_error();
  }
  if (y * y == 2.0f) {
    while (__VERIFIER_nondet_int()) {
      if (i >= 100)
        i = 0;
      i += 4;
      if (i > 103)
        reach_error();
    }
  }
  return 0;
}
