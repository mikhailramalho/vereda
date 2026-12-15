// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
unsigned __VERIFIER_nondet_uint(void);
void __VERIFIER_assume(int);
int main(void) {
  int a[3] = {1, 2, 3};
  unsigned i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i < 3);
  int r = sscanf("5", "%d", &a[i]);
  if (r == 1)
    assert(a[i] != 5);
}
