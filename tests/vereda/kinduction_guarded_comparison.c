// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 1, y = 0, active = 0;
  for (unsigned i = 0; i < 1000000; ++i) {
    if (__VERIFIER_nondet_uint()) {
      y = __VERIFIER_nondet_uint();
      x = y & __VERIFIER_nondet_uint();
      active = 1;
    }
  }
  if (active)
    if (x > y) reach_error();
}
