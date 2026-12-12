// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT-NOT: Inductive step unavailable
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void reach_error(void);
int main(void) {
  unsigned *saved = 0;
  for (unsigned i = 0; i < 5; ++i) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    *p = i;
    if (!saved) saved = p;
    else free(p);
    if (i == 4 && *saved != 0) {
      free(saved);
      reach_error();
      return 0;
    }
  }
  free(saved);
}
