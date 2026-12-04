// %c has no terminating NUL, even with a width.
// RUN: --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
#include <stdio.h>
int main(void) {
  char b[2] = {'x', 'z'};
  if (scanf("%1c", b) == 1) printf("%s", b);
}
