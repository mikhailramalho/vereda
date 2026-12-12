// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 6
// EXPECT-NOT: Inductive step unavailable
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned i = 0;
  int x = 1;
  while (__VERIFIER_nondet_uint()) {
    int *p = malloc(sizeof *p);
    if (!p) break;
    *p = i == 3 ? (-2147483647 - 1) : x;
    x = -*p;
    free(p);
    if (!x) break;
    ++i;
  }
}
