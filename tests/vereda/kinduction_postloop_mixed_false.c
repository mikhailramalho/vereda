// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

unsigned x[2];

int main(void) {
  x[__VERIFIER_nondet_uint() & 1] = 0;
  unsigned y = 0;
  for (unsigned i = 0; i < 1000000; ++i) {
    if (i >= 4 && __VERIFIER_nondet_uint())
      break;
    y = __VERIFIER_nondet_uint();
    x[1] = y;
    // The alias may break the relation on a later visit.
    if (i == 3)
      x[__VERIFIER_nondet_uint() & 1] = y + 1;
  }
  if (x[1] > y)
    reach_error();
}
