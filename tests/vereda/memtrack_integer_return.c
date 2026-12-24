// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The addresses cross both scalar and aggregate return boundaries.
#include <stdint.h>
#include <stdlib.h>
struct pair { uintptr_t x, y; };
__attribute__((noinline)) uintptr_t make(void) {
  return (uintptr_t)malloc(4);
}
__attribute__((noinline)) struct pair both(void) {
  struct pair p = {make(), make()};
  return p;
}
int main(void) {
  struct pair p = both();
  free((void *)p.x);
  free((void *)p.y);
}
