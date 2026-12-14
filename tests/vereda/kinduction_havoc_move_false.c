// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Overlapping pointer moves must retain both destination slots.
#include <string.h>
extern void __VERIFIER_assert(int);
static unsigned x;
static unsigned y, *slots[3] = { &x, &y, &y };
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    memmove(slots + 1, slots, 2 * sizeof *slots);
    if (*slots[2] < 5) ++*slots[2];
    __VERIFIER_assert(x <= 4);
  }
}
