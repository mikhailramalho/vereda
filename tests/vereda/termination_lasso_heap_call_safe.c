// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m64 --property termination --incremental-bmc --max-k-step 8
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$

#include <stdlib.h>

static unsigned step(unsigned *p) {
  *p ^= 1;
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
