// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// The default check set remains outside private heap induction (#1108, #1440).
// Each iteration allocates, accesses and releases a fresh buffer.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  for (unsigned i = 0; i < 200; ++i) {
    int *p = malloc(4 * sizeof(int));
    if (!p) return 0;
    p[0] = 17;
    p[3] = 29;
    __VERIFIER_assert(p[0] + p[3] == 46);
    free(p);
  }
}
