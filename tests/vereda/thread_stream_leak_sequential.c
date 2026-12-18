// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <stdio.h>
int main(void) {
  FILE *f = tmpfile();
  if (f) fprintf(f, "x %d\n", 1);
  return 0;
}
