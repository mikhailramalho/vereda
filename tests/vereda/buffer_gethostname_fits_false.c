// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// A name of HOST_NAME_MAX bytes does not fit HOST_NAME_MAX bytes.
#include <limits.h>
#include <string.h>
#include <unistd.h>
int main(void) {
  char big[256], h[HOST_NAME_MAX];
  if (gethostname(big, sizeof big) == 0) strcpy(h, big);
  return 0;
}
