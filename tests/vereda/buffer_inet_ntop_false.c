// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <arpa/inet.h>
int main(void) {
  char b[64]; struct in_addr a = {0};
  if (inet_ntop(AF_INET, &a, b, sizeof b)) puts(b);
  volatile size_t past = sizeof b; b[past] = 0;
  return 0; }
