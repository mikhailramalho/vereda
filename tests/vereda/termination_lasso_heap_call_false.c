// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --incremental-bmc --max-k-step 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$

#include <stdlib.h>

static unsigned step(unsigned *p) {
  *p ^= 2;
  return *p;
}
int main(void) {
  unsigned *p = malloc(sizeof *p);
  if (!p)
    return 0;
  *p = 1;
  while (step(p)) {}
  return 0;
}
