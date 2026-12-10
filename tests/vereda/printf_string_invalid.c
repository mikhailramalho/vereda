// RUN: --unwind 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: NULL pointer
#include <stdio.h>
int main(void) {
  printf("%1s", (char *)0);
}
