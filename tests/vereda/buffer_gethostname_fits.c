// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// gethostname copies utsname's nodename, char[65], so a name it returns
// always fits HOST_NAME_MAX + 1 bytes.
#include <limits.h>
#include <string.h>
#include <unistd.h>
int main(void) {
  char big[256], h[HOST_NAME_MAX + 1];
  if (gethostname(big, sizeof big) == 0) strcpy(h, big);
  return 0;
}
