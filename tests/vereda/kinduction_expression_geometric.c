// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate witness expression recurrence
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Neither a fresh input nor an additive recurrence. The register itself
// grows geometrically, but this expression advances by one modulo 2^w.
extern void reach_error(void);
int main(void) {
  unsigned long x = 3, y = 7;
  for (unsigned long i = 0; i != 100000; ++i) {
    unsigned long u = 13 * x + 9;
    y += (x - u) * (x + u) + 1;
    x = u;
  }
  if (x * x + y != 100016)
    reach_error();
}
