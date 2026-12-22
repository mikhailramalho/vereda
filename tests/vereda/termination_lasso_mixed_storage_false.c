// From #1744
// RUN: -m32 --unwind 12 --termination --prune-const-writes
// RUN: -m64 --unwind 12 --termination --prune-const-writes
// EXPECT: repeated loop-header state
// EXPECT: ^FAILED CHECK: non-termination$
#include <stdlib.h>

// A three-bit counter. Omitting any one of the three storage kinds
// would make two distinct header states look equal before step seven.
static unsigned low;
static unsigned tick(void) { return low ^= 1; }

int main(void) {
  unsigned middle[2] = {0, 0};
  unsigned *high = malloc(sizeof *high);
  if (!high)
    return 0;
  *high = 0;
  while (*high != 2 || !middle[0] || !low) {
    unsigned bit = tick();
    middle[bit & 1] ^= bit ^ 1;
    if (!bit && !middle[0])
      *high ^= 1;
  }
  return 0;
}
