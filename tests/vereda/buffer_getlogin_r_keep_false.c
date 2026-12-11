// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// A failed getlogin_r does not terminate a buffer that was not terminated.
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(void) {
  char b[64];
  memset(b, 'x', sizeof b);
  if (getlogin_r(b, 0) != 0) puts(b);
  return 0;
}
