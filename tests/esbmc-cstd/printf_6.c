#include <stdio.h>

int main()
{
  // empty format string
  printf("");
}
// Imported from ESBMC regression/cstd/printf_6
// RUN: --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
