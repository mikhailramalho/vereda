// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
volatile unsigned counter;
__attribute__((noinline)) int test(void) {
  unsigned *p = malloc(sizeof(*p));
  __VERIFIER_assume(p != 0);
  *p = counter++;
  int result = *p < 4;
  __VERIFIER_assert(*p < 6);
  free(p);
  return result;
}
int main(void) {
  unsigned body = 0;
  while (counter++ < 100 && test())
    ++body;
  __VERIFIER_assert(counter == 6);
  __VERIFIER_assert(body == 2);
}
