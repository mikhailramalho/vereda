// #1385: as lib_sprintf_missing_double_false_m32, for the long double a
// %Lf consumes, which is read from the stack on x86-64 too.
// RUN: -m64 --no-incremental-bmc
// RUN: -m32 --no-incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.array-bounds-violated\.1\]  line 11
#include <stdio.h>
static char b[8192];
int main(void)
{
  sprintf(b, "x%Lfy");
  return 0;
}
