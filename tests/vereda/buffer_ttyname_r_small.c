// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// glibc's ttyname_r fails with ERANGE whenever the size is below
// sizeof "/dev/pts/".
#include <stdlib.h>
#include <unistd.h>
void reach_error(void) { abort(); }
int main(void) {
  char b[9];
  if (ttyname_r(0, b, sizeof b) == 0) reach_error();
  return 0;
}
