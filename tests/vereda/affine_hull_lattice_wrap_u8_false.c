// Affine equalities remain independent obligations even if a queued claim rejects the sample.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 2 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 2 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned char x = 0, y = 0;
  while (__VERIFIER_nondet_uint()) {
    x += 201;
    y += 100;
  }
  if (x != (unsigned char)(2 * y)) reach_error();
  return 0;
}
