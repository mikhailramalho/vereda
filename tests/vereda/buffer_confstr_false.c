// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <unistd.h>
int main(void) {
  char b[64]; 
  if (confstr(_CS_PATH, b, sizeof b) != 0) puts(b);
  volatile size_t past = sizeof b; b[past] = 0;
  return 0; }
