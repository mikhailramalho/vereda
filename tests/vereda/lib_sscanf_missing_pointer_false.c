// #1398: sscanf's %s has no argument (C17 7.21.6.2p2).
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.array-bounds-violated\.1\]  line 9 
#include <stdio.h>
int main(void)
{
  sscanf("12 ab", "%*d %s");
  return 0;
}
