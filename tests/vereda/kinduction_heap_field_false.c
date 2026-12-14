// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT-NOT: Inductive step unavailable
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct record { unsigned tag; unsigned *buf; };
struct record state;
int main(void) {
  unsigned *initial = malloc(2 * sizeof *initial);
  if (!initial) return 0;
  *initial = 7;
  state.buf = initial;
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    *p = i == 3 ? 9 : 7;
    unsigned *old = state.buf;
    state.buf = p;
    if (old && *old != 7) reach_error();
    free(old);
    ++i;
  }
  free(state.buf);
}
