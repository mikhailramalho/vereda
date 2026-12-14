// Changing deactivation breaks pump => water == 2 at the loop header.
// The pump stays on at water == 1, so methane in the third round reaches
// the error. This is the FAILED twin of the safe pump relation (#1384).
// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: Dropped loop invariant candidate .*water.*[+] 2[*].*pump.* on the original transition
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Dropped loop invariant candidate .*water.*-2[*].*pump
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
static int water, pump;
int main(void) {
  water = pump = 0;
  while (__VERIFIER_nondet_int()) {
    int methane = !!__VERIFIER_nondet_int();
    if (__VERIFIER_nondet_int() && water < 2) ++water;
    if (pump && water > 0) --water;
    if (pump) {
      if (water == 0) pump = 0;
    } else if (water == 2 && !methane) pump = 1;
    if (methane && pump) reach_error();
  }
  return 0;
}
