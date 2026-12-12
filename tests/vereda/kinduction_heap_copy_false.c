// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Inductive step unavailable: unsupported: k-induction with an external call in the loop: malloc
// The default check set remains outside private heap induction (#1108, #1440).
// Aggregate copying retains both aliases, including the one used after release.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
struct slots { int *first; unsigned char padding[64]; int *last; };
int main(void) {
  for (unsigned i = 0; i < 200; ++i) {
    int *p = malloc(sizeof(int));
    struct slots *a = malloc(sizeof(struct slots));
    struct slots *b = malloc(sizeof(struct slots));
    if (!p || !a || !b) return 0;
    *p = 31;
    a->first = p;
    a->last = p;
    *b = *a;
    __VERIFIER_assert(b->first == p && b->last == p);
    free(b->first);
    if (i == 100) __VERIFIER_assert(*b->last == 31);
    free(a);
    free(b);
  }
}
