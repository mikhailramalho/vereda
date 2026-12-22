// From #1744
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: repeated loop-header state
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
#include <stdlib.h>

// The byte range at index one is the only changing header state.
int main(void) {
  unsigned *p = malloc(2 * sizeof *p);
  if (!p)
    return 0;
  p[1] = 0;
  while (p[1] != 3)
    p[1] = (p[1] << 1) | 1;
  return 0;
}
