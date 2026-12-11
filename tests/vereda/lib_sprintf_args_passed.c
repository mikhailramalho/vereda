// #1395: the safe twin of the lib_sprintf_missing_*_false tests.
// RUN: -m64 --no-incremental-bmc
// RUN: -m32 --no-incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
static char b[8192];
int main(void)
{
  sprintf(b, "%d %s %f", 1, "two", 3.0);
  return 0;
}
