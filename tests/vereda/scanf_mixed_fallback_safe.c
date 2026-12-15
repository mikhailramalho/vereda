// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int main(void) {
  struct { int before, value, after; float f; int last; } s = {1, 0, 2, 0, 3};
  sscanf("7 1.5", "%d%f", &s.value, &s.f);
  assert(s.before == 1 && s.after == 2 && s.last == 3);
}
