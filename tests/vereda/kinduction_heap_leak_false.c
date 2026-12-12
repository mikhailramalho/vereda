// RUN: -m32 --k-induction --max-k-step 3 --memory-leak-check
// RUN: -m64 --k-induction --max-k-step 3 --memory-leak-check
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// The default check set remains outside private heap induction (#1108, #1440).
// Iteration 100 loses a live allocation; later releases must not hide that leak.
#include <stdlib.h>
int main(void) {
  for (unsigned i = 0; i < 200; ++i) {
    int *p = malloc(sizeof(int));
    if (!p) return 0;
    *p = 7;
    if (i != 100) free(p);
  }
}
