// #1385: the safe twin of the lib_sprintf_missing_*_false tests; each
// conversion has its argument.
// RUN: -m64 --no-incremental-bmc
// RUN: -m32 --no-incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
static char b[8192];
int main(void)
{
  sprintf(b, "x%fy%Lfz", 1.5, 2.5L);
  return 0;
}
