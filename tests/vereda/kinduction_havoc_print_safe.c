// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
#include <stdio.h>
extern void __VERIFIER_assert(int);
static volatile int untouched;
static int first, count;

int main(void) {
  untouched = 42;
  for (unsigned i = 0; i < 100; ++i) {
    printf("%ni=%u%n", &first, i, &count);
  }
  __VERIFIER_assert(untouched == 42);
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
