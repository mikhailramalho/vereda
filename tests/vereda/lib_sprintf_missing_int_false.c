// #1395: sprintf's %d has no argument (C17 7.21.6.1p2).
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[\w+\.array-bounds-violated\.1\]
#include <stdio.h>
static char b[8192];
int main(void)
{
  sprintf(b, "x%dy");
  return 0;
}
