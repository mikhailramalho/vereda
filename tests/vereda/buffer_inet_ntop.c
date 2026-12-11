// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <arpa/inet.h>
int main(void) {
  char b[64]; struct in_addr a = {0};
  if (inet_ntop(AF_INET, &a, b, sizeof b)) puts(b);
  return 0; }
