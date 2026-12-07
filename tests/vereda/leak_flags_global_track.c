// RUN: -m32 --memory-leak-check --no-reachable-memory-leak -DRETURN_MAIN
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak -DRETURN_MAIN
// RUN: -m32 --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED.*forgotten memory
// EXPECT: \[INFO\] Checks: .*memory-leak
// A global roots the allocation at exit and after main returns.
#include <stdlib.h>
void *root;
int main(void) {
  root = malloc(4);
#ifdef RETURN_MAIN
  return 0;
#else
  exit(0);
#endif
}
