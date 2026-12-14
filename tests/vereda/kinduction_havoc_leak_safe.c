// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops --memory-leak-check
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops --memory-leak-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Inductive step unavailable
// Each replacement releases the preceding allocation.
#include <stdlib.h>

int main(void) {
  unsigned *last = 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    if (i != 4 || !0) free(last);
    last = p;
  }
  free(last);
}
