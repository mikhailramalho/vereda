// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A pointer copied through heap storage retains its allocation identity.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
struct slot { int *pointer; };
int main(void) {
  for (unsigned i = 0; i < 200; ++i) {
    int *p = malloc(sizeof(int));
    struct slot *s = malloc(sizeof(struct slot));
    if (!p || !s) return 0;
    s->pointer = p;
    *s->pointer = 23;
    __VERIFIER_assert(*p == 23);
    free(s->pointer);
    free(s);
  }
}
