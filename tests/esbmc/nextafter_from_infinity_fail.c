#include <assert.h>
#include <float.h>
#include <math.h>

int main()
{
  double r = nextafter(INFINITY, 0.0);
  assert(r == DBL_MAX);
  assert(isinf(r));
  return 0;
}
// Imported from ESBMC regression/esbmc/nextafter_from_infinity_fail
// RUN: --multi-property
// EXPECT: ^\s*FAILED\s+\[main\.assertion\.\d+\]\s+line +9\s
// EXPECT: ^VERIFICATION FAILED$
