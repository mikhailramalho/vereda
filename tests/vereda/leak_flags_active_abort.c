// RUN: -m32 --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED.*forgotten memory
// EXPECT: \[INFO\] Checks: .*memory-leak
// An active local still roots this allocation when abort is inspected.
#include <stdlib.h>
int main(void) { void *volatile p = malloc(4); (void)p; abort(); }
