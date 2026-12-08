// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
volatile unsigned counter;
int main(void) {
  while (counter++ < 2) {
    unsigned *p = malloc(sizeof(*p));
    if (!p) {
      __VERIFIER_assert(counter <= 2);
      while (1) {}
    }
    *p = counter;
    __VERIFIER_assert(*p == counter);
    free(p);
  }
  __VERIFIER_assert(counter == 2);
}
