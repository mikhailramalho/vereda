// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// The default check set remains outside private heap induction (#1108, #1440).
// Two live allocations from the same site are distinct before either is freed.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  int *older = 0;
  for (unsigned i = 0; i < 200; ++i) {
    int *p = malloc(sizeof(int));
    if (!p) return 0;
    *p = 1;
    if (older) {
      int different = p != older;
      free(older);
      if (i == 100) {
        free(p);
        __VERIFIER_assert(!different);
        p = 0;
      }
    }
    older = p;
  }
}
