// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate witness expression recurrence
// EXPECT: ^VERIFICATION UNKNOWN
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 3, y = 7;
  for (unsigned i = 0; i != 4; ++i) {
    unsigned u = __VERIFIER_nondet_uint() & 15;
    y += x * x - u * u + 7;
    x = u;
    if (i == 2 && __VERIFIER_nondet_uint())
      ++y;
  }
  if (x * x + y != 44)
    reach_error();
}
