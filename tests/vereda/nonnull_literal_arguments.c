// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^Properties: 2 checked, 0 passed, 2 failed, 0 not checked$
// EXPECT: ^VERIFICATION FAILED$
// The stream and the format are separate contracts, even for the same null.
#include <stdio.h>
int main(void) {
  fprintf((FILE *)0, (const char *)0);
  return 0;
}
