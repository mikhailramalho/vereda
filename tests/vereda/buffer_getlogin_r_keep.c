// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// getlogin_r writes the name only once it fits; a failure leaves b alone.
#include <stdio.h>
#include <unistd.h>
int main(void) {
  char b[64] = "nobody";
  getlogin_r(b, sizeof b);
  puts(b);
  return 0;
}
