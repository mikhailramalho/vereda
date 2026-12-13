// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops --memory-leak-check
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops --memory-leak-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Overwriting the last reference loses an earlier generation.
#include <stdlib.h>

int main(void) {
  unsigned *last = 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = malloc(sizeof *p);
    if (!p) break;
    if (i != 4 || !1) free(last);
    last = p;
  }
  free(last);
}
