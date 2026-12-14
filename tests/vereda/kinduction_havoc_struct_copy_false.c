// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Copying whole records also copies the destination address.
#include <string.h>
extern void __VERIFIER_assert(int);
static unsigned x;
struct record { unsigned *p; unsigned n; };
static struct record a = { &x, 0 }, b;
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    b = a;
    if (*b.p < 5) ++*b.p;
    ++a.n;
    __VERIFIER_assert(x <= 4);
  }
}
