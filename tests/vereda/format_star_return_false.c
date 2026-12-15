// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
int main(void) {
  int w = __VERIFIER_nondet_int();
  __VERIFIER_assume(w >= -6 && w <= 6);
  int n = -1;
  int r = printf("%*d|%n", w, 7, &n);
  if (r >= 0)
    assert(n == 2);
  return 0;
}
