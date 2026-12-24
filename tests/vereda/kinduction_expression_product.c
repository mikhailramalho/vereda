// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate witness expression recurrence
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 3, y = 7, z = 5;
  for (unsigned i = 100000; i != 0; --i) {
    unsigned u = __VERIFIER_nondet_uint();
    unsigned v = __VERIFIER_nondet_uint();
    y += x * z - u * v + 7;
    x = u;
    z = v;
  }
  if (x * z + y != 700022)
    reach_error();
}
