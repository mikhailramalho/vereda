// RUN: -m32 --ub-uninit-check --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>
extern void reach_error(void);
unsigned char a[68] = {[0 ... 67] = 3};
unsigned char source[64] = {[0 ... 63] = 7};
int main(void) {
  for (unsigned i = 2; i < 66; ++i) a[i] = 7;
  if (!(a[0] == 3 && a[1] == 3 && a[2] == 7 && a[33] == 7 && a[65] == 7 && a[66] == 3 && a[67] == 3)) reach_error();
  return 0;
}
