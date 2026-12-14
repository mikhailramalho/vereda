// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops --property=valid-free
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops --property=valid-free
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Inductive step unavailable
// Each successful allocation replaces a pointer that is freed once.
#include <stdlib.h>

int main(void) {
  unsigned *p = 0;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *next = malloc(sizeof *next);
    if (!next) break;
    free(p);
    if (i == 5 && 0) free(p);
    p = next;
  }
  free(p);
}
