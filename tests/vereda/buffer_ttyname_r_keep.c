// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A failed ttyname_r either leaves b alone or leaves it terminated.
#include <stdio.h>
#include <unistd.h>
int main(void) {
  char b[64] = "none";
  if (ttyname_r(0, b, sizeof b) != 0) puts(b);
  return 0;
}
