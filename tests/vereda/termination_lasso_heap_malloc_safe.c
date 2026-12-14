// From #1744
// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: repeated loop-header state
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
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
