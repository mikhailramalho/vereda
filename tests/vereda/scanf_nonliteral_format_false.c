// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int main(void) {
  char buf[8] = {0};
  char fmt[3] = {'%', 's', 0};
  int r = sscanf("x", fmt, buf);
  if (r == 1)
    assert(buf[0] == 0);
}
