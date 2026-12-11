#include <stdlib.h>

int main(void)
{
  int *p = NULL;
  return *p;
}
// Imported from ESBMC regression/esbmc/cwe_sarif
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
