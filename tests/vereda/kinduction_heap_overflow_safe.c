// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 6
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  int x = 1;
  while (__VERIFIER_nondet_uint()) {
    int *p = malloc(sizeof *p);
    if (!p) break;
    *p = x;
    x = -*p;
    free(p);
    if (!x) break;
  }
}
