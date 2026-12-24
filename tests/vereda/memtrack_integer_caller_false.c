// RUN: -m32 --property valid-memsafety --multi-property
// RUN: -m64 --property valid-memsafety --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// EXPECT: FAILED +\[lose.memory-leak
// A live address cannot keep an unrelated allocation reachable.
#include <stdint.h>
#include <stdlib.h>
__attribute__((noinline)) void lose(void) {
  void *lost = malloc(8);
  if (lost)
    *(int *)lost = 1;
}
int main(void) {
  uintptr_t x = (uintptr_t)malloc(4);
  if (!x)
    return 0;
  lose();
  free((void *)x);
}
