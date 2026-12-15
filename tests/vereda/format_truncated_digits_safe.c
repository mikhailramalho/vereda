// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
int main(void) {
  int x = __VERIFIER_nondet_int();
  __VERIFIER_assume(x >= 10000 && x <= 99999);
  char b[6] = "ZZZZZ";
  int n = -1;
  int r = snprintf(b, 3, "%d%n", x, &n);
  assert(r == 5 && n == 5 && b[2] == 0 && b[3] == 'Z' && b[0] >= '1' &&
         b[0] <= '9' && b[1] - '0' == (x / 1000) % 10);
  return 0;
}
