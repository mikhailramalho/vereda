// #1398: the safe twin of the lib_*printf_missing_*_false tests: * widths and
// precisions take an argument each, %% and %m (glibc) none, and an argument
// past those the format reads is defined (C17 7.21.6.1p2).
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
int main(void)
{
  printf("%d%% %*d %.*f %-*.*s %m\n", 1, 4, 2, 3, 2.5, 6, 2, "abc");
  fprintf(stderr, "%5.2Lf %c %p %lld\n", 1.5L, 65, (void *)0, 7LL, "unread");
  return 0;
}
