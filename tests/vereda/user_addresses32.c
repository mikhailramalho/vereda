// RUN: -m32 --user-addresses
// EXPECT: ^VERIFICATION FAILED$
// A 32-bit user program may own the upper half.
#include <assert.h>
#include <stdint.h>
int main(void) {
  char local[16];
  assert((intptr_t)(local + 16) > 0);
}
