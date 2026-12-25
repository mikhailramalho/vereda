// RUN: -m32 --property termination --max-k-step 1 -DTYPE=char
// RUN: -m64 --property termination --max-k-step 1 -DTYPE=char
// RUN: -m32 --property termination --max-k-step 1 -DTYPE=int
// RUN: -m64 --property termination --max-k-step 1 -DTYPE=int
// RUN: -m32 --property termination --max-k-step 1 -DTYPE=int64_t
// RUN: -m64 --property termination --max-k-step 1 -DTYPE=int64_t
// EXPECT-NOT: ^TRUE$
// A function outside the program returns the object. Nothing bounds its size,
// and it may hold both addresses that this loop reads in turn.
#include <stdint.h>
extern TYPE *outside(void);
int main(void) {
  char *p = (char *)outside();
  __SIZE_TYPE__ i = 0;
  while (*(TYPE *)(p + i))
    i += (__SIZE_TYPE__)1 << (8 * sizeof i - 1);
  return 0;
}
