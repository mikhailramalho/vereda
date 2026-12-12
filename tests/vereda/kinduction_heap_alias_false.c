// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// The default check set remains outside private heap induction (#1108, #1440).
// An alias remains dangling after release; the access is delayed beyond the base bound.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  for (unsigned i = 0; i < 200; ++i) {
    int *p = malloc(sizeof(int));
    if (!p) return 0;
    int *q = p;
    *q = 23;
    free(q);
    if (i == 100) __VERIFIER_assert(*p == 23);
  }
}
