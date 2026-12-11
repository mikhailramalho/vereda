// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A failed strftime never writes s[n - 1], so b stays terminated.
#include <stdio.h>
#include <time.h>
int main(void) {
  char b[8];
  struct tm t = {0};
  b[7] = 0;
  if (strftime(b, sizeof b, "%Y-%m-%d", &t) == 0) puts(b);
  return 0;
}
