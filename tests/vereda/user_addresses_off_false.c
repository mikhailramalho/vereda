// RUN:
// EXPECT: ^VERIFICATION FAILED$
// Without --user-addresses an object may lie anywhere.
#include <assert.h>
#include <stdint.h>
int main(void) {
  char local[16];
  assert((intptr_t)(local + 16) > 0);
}
