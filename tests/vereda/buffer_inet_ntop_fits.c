// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An IPv4 address's text always fits INET_ADDRSTRLEN, so copying it from a
// larger buffer into one of that size is safe.
#include <arpa/inet.h>
#include <string.h>
int main(void) {
  char wide[64], small[INET_ADDRSTRLEN];
  struct in_addr a = {0};
  if (inet_ntop(AF_INET, &a, wide, sizeof wide))
    strcpy(small, wide);
  return 0;
}
