// RUN: -m32 --max-k-step=1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// RUN: -m64 --max-k-step=1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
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
