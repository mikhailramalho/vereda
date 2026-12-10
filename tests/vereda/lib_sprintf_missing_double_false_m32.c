// #1385: the model reads the double a %f consumes and ignores its value;
// the read must keep its check that the argument was passed (C17
// 7.21.6.1p2: with too few arguments the behaviour is undefined).
// RUN: -m32 --no-incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.array-bounds-violated\.1\]  line 11
#include <stdio.h>
static char b[8192];
int main(void)
{
  sprintf(b, "x%fy");
  return 0;
}
