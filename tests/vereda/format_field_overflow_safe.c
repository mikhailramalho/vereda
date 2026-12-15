// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
int main(void) {
  char b[4];
  int r = snprintf(b, sizeof b, "%2147483648d", 1);
  if (r >= 0)
    reach_error();
  return 0;
}
