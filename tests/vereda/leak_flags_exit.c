// RUN: -m32 --memory-leak-check
// RUN: -m32 --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --memory-leak-check
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*\[.*memory-leak\.[0-9]+\].*dereference failure: forgotten memory
// EXPECT: \[INFO\] Checks: .*memory-leak
// Overwrite the only root before exit; there is no earlier return checkpoint.
#include <stdlib.h>
int main(void) { void *volatile p = malloc(4); p = 0; exit(0); }
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak
