// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdio.h>
extern void __VERIFIER_assert(int);
static volatile int untouched;
static int first, count;

int main(void) {
  untouched = 42;
  for (unsigned i = 0; i < 100; ++i) {
    __VERIFIER_assert(count == 0);
    printf("%ni=%u%n", &first, i, &count);
  }
}
