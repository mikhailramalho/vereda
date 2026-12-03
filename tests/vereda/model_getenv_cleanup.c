// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^TRUE$
// getenv's string is not the program's to free (#773).
#include <stdlib.h>
int main(void) {
  char *v = getenv("HOME");
  return v && v[0] == 'x';
}
