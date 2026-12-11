// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// ttyname_r fails on a bad descriptor (EBADF) before writing anything.
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(void) {
  char b[64];
  memset(b, 'x', sizeof b);
  if (ttyname_r(-1, b, sizeof b) != 0) puts(b);
  return 0;
}
