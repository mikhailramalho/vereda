// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A stored numeric address survives earlier iterations.
#include <stdint.h>
extern void __VERIFIER_assert(int);
static unsigned x;
static volatile uintptr_t addr;
int main(void) {
  addr = (uintptr_t)&x;
  for (unsigned i = 0; i < 8; ++i) {
    unsigned *p = (unsigned *)addr;
    if (*p < 5) ++*p;
    __VERIFIER_assert(x <= 4);
  }
}
