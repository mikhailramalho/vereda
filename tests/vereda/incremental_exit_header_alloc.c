// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
unsigned counter;
__attribute__((noinline)) int test(void) {
  unsigned *p = malloc(sizeof(*p));
  if (!p)
    abort();
  *p = counter;
  int more = counter++ < 2;
  __VERIFIER_assert(*p + 1 == counter);
  free(p);
  return more;
}
int main(void) {
  unsigned body = 0;
  while (test())
    ++body;
  __VERIFIER_assert(counter == 3);
  __VERIFIER_assert(body == 2);
}
