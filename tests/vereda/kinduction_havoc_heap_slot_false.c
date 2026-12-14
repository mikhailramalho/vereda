// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The saved pointer leads to a pre-existing heap object.
#include <stdlib.h>
extern void __VERIFIER_assert(int);
static unsigned *volatile slot;
int main(void) {
  slot = calloc(1, sizeof *slot);
  if (!slot) return 0;
  for (unsigned i = 0; i < 8; ++i) {
    if (*slot < 5) ++*slot;
    __VERIFIER_assert(*slot <= 4);
  }
  free(slot);
}
