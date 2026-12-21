// RUN: -m64 --ub-uninit-check --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>
extern void reach_error(void);
unsigned char a[68] = {[0 ... 67] = 3};
unsigned char source[64] = {[0 ... 63] = 7};
int main(void) {
  memcpy(a + 2, source, 64);
  if (!(a[2] == 8)) reach_error();
  return 0;
}
