// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^Properties: 2 checked, 0 passed, 2 failed, 0 not checked$
// EXPECT: FAILED +\[main\.null-pointer-dereference\.1\] +line 9
// EXPECT: FAILED +\[main\.null-pointer-dereference\.2\] +line 10
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
int main(void) {
  fclose((FILE *)0);
  fputs("x", (FILE *)0);
  return 0;
}
