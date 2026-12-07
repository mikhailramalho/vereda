// RUN: -m32 --property=valid-memcleanup --max-k-step=1
// RUN: -m64 --property=valid-memcleanup --max-k-step=1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Memory safety follows
#include <stdlib.h>
extern void __VERIFIER_assume(int);
static void *saved;
int main(void) {
  saved = malloc(4);
  __VERIFIER_assume(saved != 0);
  return 0;
}
