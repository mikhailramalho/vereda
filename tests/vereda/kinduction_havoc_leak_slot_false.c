// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops --property=valid-memcleanup
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops --property=valid-memcleanup
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A pointer slot can be overwritten before the exit leak check.
#include <stdlib.h>
static unsigned *slot;
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    if (i != 4 || !1) free(slot);
    slot = p;
  }
  free(slot);
  slot = 0;
}
