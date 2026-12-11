// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// For an unknown number GNU strerror_r writes "Unknown error 99999" into b,
// past its four bytes when told it has 64.
#define _GNU_SOURCE
#include <string.h>
int main(void) {
  char b[4];
  return strerror_r(99999, b, 64) == 0;
}
