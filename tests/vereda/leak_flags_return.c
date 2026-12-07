// RUN: -m32 --memory-leak-check
// RUN: -m32 --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --memory-leak-check
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*\[.*memory-leak\.[0-9]+\].*dereference failure: forgotten memory
// EXPECT: \[INFO\] Checks: .*memory-leak
// Main has ended, so its local pointer is no longer a reachability root.
#include <stdlib.h>
int main(void) { void *p = malloc(4); return p == 0; }
