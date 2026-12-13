// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Copying a pointer into a local preserves the target.
#include <string.h>
extern void __VERIFIER_assert(int);
static unsigned x;
static unsigned *slot = &x;
int main(void) {
  unsigned *p;
  for (unsigned i = 0; i < 8; ++i) {
    memcpy(&p, &slot, sizeof p);
    if (*p < 5) ++*p;
    __VERIFIER_assert(x <= 4);
  }
}
