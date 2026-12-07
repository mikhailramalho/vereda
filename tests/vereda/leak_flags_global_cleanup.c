// RUN: -m32 --memory-leak-check
// RUN: -m64 --memory-leak-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*\[.*memory-leak\.[0-9]+\].*dereference failure: forgotten memory
// EXPECT: \[INFO\] Checks: .*memory-leak
// Even globally reachable storage must be freed under memcleanup.
#include <stdlib.h>
void *root;
int main(void) { root = malloc(4); exit(0); }
