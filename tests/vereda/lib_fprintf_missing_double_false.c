// #1398: fprintf's second conversion has no argument (C17 7.21.6.1p2).
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.array-bounds-violated\.1\]  line 9 
#include <stdio.h>
int main(void)
{
  fprintf(stderr, "%d %f\n", 1);
  return 0;
}
