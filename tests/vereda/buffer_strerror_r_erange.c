// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// glibc's XSI strerror_r terminates the truncated text it fails with ERANGE.
#include <stdio.h>
#include <string.h>
int main(void) {
  char b[4];
  if (strerror_r(1, b, sizeof b) != 0) puts(b);
  return 0;
}
