// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// Given a size past the array, strerror_r copies the text past it.
#include <string.h>
int main(void) {
  char b[4];
  return strerror_r(1, b, 64);
}
