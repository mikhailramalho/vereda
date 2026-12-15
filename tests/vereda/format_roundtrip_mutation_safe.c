// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x < 100 || x > 199)
    return 0;
  char b[16];
  sprintf(b, "%d", x);
  char *alias = b;
  alias[0] = '2';
  int y = 0;
  int r = sscanf(b, "%d", &y);
  if (r != 1 || y == x)
    reach_error();
}
