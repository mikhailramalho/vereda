// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// GNU strerror_r returns a static text or b, never null.
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
int main(void) {
  char b[64];
  puts(strerror_r(1, b, sizeof b));
  return 0;
}
