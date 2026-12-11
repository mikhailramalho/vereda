// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <unistd.h>
int main(void) {
  char b[64]; 
  if (ttyname_r(0, b, sizeof b) == 0) puts(b);
  return 0; }
