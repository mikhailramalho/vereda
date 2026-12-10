// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Properties: 2 checked, 0 passed, 2 failed
// The string read and %n write at one call remain separate NULL claims.
#include <stdio.h>
int main(void) {
  printf("%s%n", (char *)0, (int *)0);
}
