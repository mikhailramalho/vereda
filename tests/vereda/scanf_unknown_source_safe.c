// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int main(int argc, char **argv) {
  struct { int before, value, after; } s = {1, 0, 2};
  if (argc > 1)
    sscanf(argv[1], "%d", &s.value);
  assert(s.before == 1 && s.after == 2);
}
