// Integer header phis: two affine branch images, including unsigned wrap.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 2 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 2 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n == 0 || n > 32) return 0;
  unsigned x = 1, y = 6;
  for (unsigned i = 0; i < n; ++i) {
    if (__VERIFIER_nondet_uint()) {
      unsigned old = x;
      x = 4*x + 9*y;
      y = 0u-old-2*y;
    } else {
      x += 3;
      y -= 1;
    }
  }
  if (x + 3*y != 20) reach_error();
  return 0;
}
