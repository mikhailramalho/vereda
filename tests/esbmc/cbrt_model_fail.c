#include <assert.h>
#include <math.h>

int main()
{
  double r = cbrt(2.0);
  assert(r > 1.2599 && r < 1.26);
  assert(r == 1.25);
  return 0;
}
// Imported from ESBMC regression/esbmc/cbrt_model_fail
// RUN: --multi-property
// EXPECT: ^\s*FAILED\s+\[main\.assertion\.\d+\]\s+line +8\s
// EXPECT: ^VERIFICATION FAILED$
