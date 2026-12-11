// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <unistd.h>
int main(void) {
  char b[64]; 
  if (gethostname(b, sizeof b) == 0) puts(b);
  return 0; }
