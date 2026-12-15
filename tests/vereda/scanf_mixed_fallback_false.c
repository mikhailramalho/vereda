// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int main(void) {
  int value = 0;
  float f = 0;
  int r = sscanf("7 1.5", "%d%f", &value, &f);
  if (r == 2)
    assert(value == 0);
}
