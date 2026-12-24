// RUN: --user-addresses
// EXPECT: ^VERIFICATION FAILED$
// The flag says only that addresses are not negative. An object may still lie
// anywhere in the lower half.
#include <assert.h>
#include <stdint.h>
int main(void) {
  char local[16];
  assert((uintptr_t)local < (uintptr_t)1 << 62);
}
