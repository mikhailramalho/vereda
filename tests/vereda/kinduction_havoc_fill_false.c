// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A byte fill changes part of the object reached through a slot.
#include <string.h>
extern void __VERIFIER_assert(int);
static unsigned char x[3], *volatile slot = x + 1;
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    if (x[1] < 5) memset(slot, x[1] + 1, 1);
    __VERIFIER_assert(x[1] <= 4);
  }
}
