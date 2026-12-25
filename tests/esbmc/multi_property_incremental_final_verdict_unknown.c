/* The twin of multi_property_incremental_final_verdict: no claim is violated
   within --max-k-step, so exhausting the bound must still report
   VERIFICATION UNKNOWN (esbmc/esbmc#7900). */
#include <assert.h>
int main()
{
  unsigned x = 0;
  while (1)
  {
    assert(x != 100);
    ++x;
  }
}
// Imported from ESBMC regression/esbmc/multi_property_incremental_final_verdict_unknown
// Exercise bound exhaustion without the exact periodic summary.
// RUN: --incremental-bmc --multi-property --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 6$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: VERIFICATION SUCCESSFUL
