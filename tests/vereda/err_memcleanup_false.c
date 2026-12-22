// RUN: -m32 -DKIND=0 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// RUN: -m64 -DKIND=0 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// RUN: -m32 -DKIND=1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// RUN: -m64 -DKIND=1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <err.h>
#include <stdlib.h>
static void *p;
int main(void) {
  p = malloc(4);
#if KIND == 0
  err(1, "bye");
#else
  errx(1, "bye");
#endif
}
