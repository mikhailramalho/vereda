// Affine equalities remain independent obligations even if a queued claim rejects the sample.
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned long a = 0, b = 0, c = 0;
  while (__VERIFIER_nondet_uint()) {
    a += 1;
    b += 2;
    c += 3;
  }
  if (c != a + b) reach_error();
  return 0;
}
