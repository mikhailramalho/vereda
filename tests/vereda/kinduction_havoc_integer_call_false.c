// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// An integer crosses a call boundary before the store.
#include <stdint.h>
extern void __VERIFIER_assert(int);
static unsigned x;
static void bump(uintptr_t p) {
  unsigned *v = (unsigned *)p;
  if (*v < 5) ++*v;
}
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    bump((uintptr_t)&x);
    __VERIFIER_assert(x <= 4);
  }
}
