// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A numeric offset selects a later field.
#include <stdint.h>
extern void __VERIFIER_assert(int);
static unsigned a[3];
static volatile uintptr_t addr;
int main(void) {
  addr = (uintptr_t)a;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = (unsigned *)(addr + (i >= 2) * sizeof(unsigned));
    if (*p < 5) ++*p;
    __VERIFIER_assert(a[1] <= 4);
  }
}
