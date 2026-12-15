// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  char b[16];
  sprintf(b, "%d", x);
  int y = 0;
  int r = sscanf(b, "%d", &y);
  assert(r == 1 && y == x);
  assert(b[0] != '-' || b[1] != '8');
  return 0;
}
