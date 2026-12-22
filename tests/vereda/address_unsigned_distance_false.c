// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdint.h>

char a[3], b[7];

int main(void) {
  uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
  // The two observed arrays can be adjacent.
  assert((x < y ? y - x : x - y) >= sizeof b);
  return 0;
}
