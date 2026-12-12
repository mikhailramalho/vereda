// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The destination written through this effect must belong to the havoc plan.
extern void __VERIFIER_error(void);
#include <string.h>
static unsigned value;
static volatile unsigned bytes = sizeof(unsigned);
int main(void) {
  unsigned next = 0;
  for (unsigned i = 0; i < 100; ++i) {
    next = value + 1;
    memcpy(&value, &next, bytes);
    if (value == 6) __VERIFIER_error();
  }
}
