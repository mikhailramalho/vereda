// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION SUCCESSFUL$
// At tick's return the caller holds the only address in an integer.
#include <stdint.h>
#include <stdlib.h>
int c;
__attribute__((noinline)) void tick(void) { c++; }
int main(void) {
  uintptr_t x = (uintptr_t)malloc(4);
  if (!x)
    return 0;
  tick();
  free((void *)x);
}
