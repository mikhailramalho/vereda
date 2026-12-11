// #1398: scanf's second %d has no argument (C17 7.21.6.2p2).
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.array-bounds-violated\.1\]  line 10 
#include <stdio.h>
int main(void)
{
  int a = 0;
  scanf("%d %d", &a);
  return 0;
}
