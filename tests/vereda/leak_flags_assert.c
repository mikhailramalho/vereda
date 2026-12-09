// RUN: -m32 --memory-leak-check --multi-property
// RUN: -m32 --memory-leak-check --no-reachable-memory-leak --multi-property
// RUN: -m64 --memory-leak-check --multi-property
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*\[.*memory-leak\.[0-9]+\].*dereference failure: forgotten memory
// EXPECT: FAILED.*\[.*assertion\.[0-9]+\]
// EXPECT: \[INFO\] Checks: .*memory-leak
// Multi-property must report both the assertion and the unreachable leak.
#include <stdlib.h>
#include <assert.h>
int main(void) { void *volatile p = malloc(4); p = 0; assert(0); return 0; }
