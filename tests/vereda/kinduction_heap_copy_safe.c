// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Aggregate copying preserves both pointer fields before a single release.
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

    free(a);
    free(b);
  }
}
