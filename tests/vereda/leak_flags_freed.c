// RUN: -m32 --memory-leak-check
// RUN: -m32 --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --memory-leak-check
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED.*forgotten memory
// EXPECT: \[INFO\] Checks: .*memory-leak
// Both leak modes accept a fully freed allocation.
#include <stdlib.h>
int main(void) { void *p = malloc(4); free(p); return 0; }
