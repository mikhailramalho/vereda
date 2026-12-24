// RUN: --user-addresses
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
int global;
int main(void) {
  char local[16];
  char *heap = malloc(16);
  assert((intptr_t)&global > 0);
  assert((intptr_t)(local + 16) > 0);
  assert(!heap || (intptr_t)(heap + 16) > 0);
}
