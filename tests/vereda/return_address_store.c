// RUN:
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdint.h>
static void *volatile saved;
int main(void) {
  void *p = __builtin_return_address(0);
  saved = p;
  assert(saved == p);
  uintptr_t bits = (uintptr_t)p;
  assert((void *)bits == p);
}
