// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
int main(void) {
  char b[4];
  if (scanf("%3s", b) == 1) printf("%s", b);
  return 0;
}
