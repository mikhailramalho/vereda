// --interval-analysis simplifies the unused libm models <math.h> pulls in,
// whose remainder() call must not become a floating-point-only node.
#include <math.h>
int main()
{
  return 0;
}
// Imported from ESBMC regression/esbmc/github_10774_interval_fixedbv
// RUN: --ub-div-by-zero-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
