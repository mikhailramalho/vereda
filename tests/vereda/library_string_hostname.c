// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// gethostname and inet_ntop end the name they write when they succeed, so
// access and inet_addr read a string.
#include <arpa/inet.h>
#include <unistd.h>

int main(void) {
  char h[256];
  if (gethostname(h, sizeof h) == 0)
    access(h, F_OK);
  struct in_addr a = {htonl(0x7f000001)};
  char b[INET_ADDRSTRLEN];
  if (inet_ntop(AF_INET, &a, b, sizeof b))
    return inet_addr(b) == 0;
  return 0;
}
