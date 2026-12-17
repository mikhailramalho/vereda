// A loop whose exit test folds to staying in, forever, is still cut: it
// unrolls past the bound only up to the largest bound, and incremental BMC
// raises the bound to --max-k-step and gives up as it did before (#1325).
// --multi-property skips the invariant-load proof, which would show the
// error call unreachable (g is never written) and answer at once (#1981).
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 20 --multi-property -m32
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 20 --multi-property -m64
// EXPECT: Checking bound k = 20$
// EXPECT: ^VERIFICATION UNKNOWN
extern void reach_error(void);
int g;
int main(void) {
  while (!g)
    ;
  reach_error();
  return 0;
}
