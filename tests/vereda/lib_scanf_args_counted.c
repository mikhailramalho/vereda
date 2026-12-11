// #1398: the safe twin of the lib_*scanf_missing_*_false tests: a suppressed
// assignment takes no argument, and neither does %%.
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
int main(void)
{
  int a = 0, n = 0;
  char s[8], set[4];
  scanf("%d %*d %7s%% %3[a-z]%n", &a, s, set, &n);
  sscanf("12 34", "%*d %d", &a);
  fscanf(stdin, "%*s %d", &a);
  return 0;
}
