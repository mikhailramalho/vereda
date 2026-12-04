#include <limits.h>

int main(void)
{
  int x = INT_MAX;
  return x + 1;
}
// Imported from ESBMC regression/esbmc/cwe_overflow
// RUN: --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  arithmetic overflow on add$
