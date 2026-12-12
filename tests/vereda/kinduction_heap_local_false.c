// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 6
// EXPECT-NOT: Inductive step unavailable
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned *p = calloc(1, sizeof *p);
    if (!p) break;
    *p += i;
    unsigned value = *p;
    free(p);
    if (i == 3 && value != 4) reach_error();
    ++i;
  }
}
