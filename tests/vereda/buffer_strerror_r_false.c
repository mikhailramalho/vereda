// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <string.h>
int main(void) {
  char b[64]; 
  if (strerror_r(1, b, sizeof b) == 0) puts(b);
  volatile size_t past = sizeof b; b[past] = 0;
  return 0; }
