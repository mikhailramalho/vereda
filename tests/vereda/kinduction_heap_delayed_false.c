// RUN: --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Keep the first allocation; the eighth iteration violates the property.
// The modulo counter keeps arithmetic defined for arbitrarily many iterations.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned *saved = 0;
  unsigned count = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned *p = malloc(sizeof *p);
    if (!p)
      break;
    *p = count;
    if (!saved)
      saved = p;
    else
      free(p);
    if (count == 7 && *saved == 0) {
      free(saved);
      reach_error();
      return 0;
    }
    count = (count + 1) % 8;
  }
  free(saved);
}
