// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdint.h>

char a[3], b[7];

int main(void) {
  uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
  assert((x < y ? y - x : x - y) >= sizeof a);
  assert(!(x - y < sizeof a));
  assert(sizeof a <= y - x);
  assert(!(sizeof a > x - y));
  return 0;
}
