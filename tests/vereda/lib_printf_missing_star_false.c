// #1398: the * width takes the only argument and %s has none (C17 7.21.6.1p2).
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.array-bounds-violated\.1\]  line 9 
#include <stdio.h>
int main(void)
{
  printf("%*s\n", 5);
  return 0;
}
