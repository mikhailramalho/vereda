#include <math.h>
int main(void)
{
  return 0;
}
// Imported from ESBMC regression/witnesses_validate/reachsafety-violationwitness/target_after_bundled_initializer
// Needs: --validate-violation-witness --witness witness.yml
// RUN: --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check --incremental-bmc --validate-violation-witness --witness witness.yml
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict none
