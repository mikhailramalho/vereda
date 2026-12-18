// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <stdio.h>
static FILE *out;
int main(void) {
  out = tmpfile();
  FILE *n = tmpfile();
  if (n) out = n;
  if (out) fprintf(out, "x %d\n", 1);
  return 0;
}
