// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <time.h>
int main(void) {
  char b[64]; struct tm t = {0};
  if (strftime(b, sizeof b, "%Y", &t)) puts(b);
  volatile size_t past = sizeof b; b[past] = 0;
  return 0; }
