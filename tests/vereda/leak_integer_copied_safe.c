// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The address goes through a call, memory and a mask that is undone.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
uintptr_t g, h;
static __attribute__((noinline)) uintptr_t hide(uintptr_t x) { return x ^ 0xff; }
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  g = hide((uintptr_t)p);
  p = 0;
  h = g ^ 0xff;
  g = 0;
  return 0;
}
