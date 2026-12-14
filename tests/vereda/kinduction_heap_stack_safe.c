// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT-NOT: Inductive step unavailable
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned state[2];
  state[0] = 7;
  state[1] = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    *p = 7;

    if (state[0] != 7) reach_error();
    state[0] = *p;
    state[1] = (state[1] + 1) % 8;
    free(p);
  }
  return 0;
}
