/* The same loop with nothing violated within the bound: the run ends UNKNOWN
   and every row says so, rather than the base cases reporting proofs. */
#include <assert.h>

int main()
{
  int x = 0;
  while (1)
  {
    assert(x != 100);
    ++x;
  }
}
// Imported from ESBMC regression/esbmc/multi_property_kinduction_exhausted_k_undecided
// Exercise bound exhaustion without the exact periodic summary.
// RUN: --k-induction --multi-property --max-k-step 5 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 5$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: VERIFICATION SUCCESSFUL
