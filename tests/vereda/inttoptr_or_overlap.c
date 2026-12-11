// The address already contains bit 2: OR is not addition.
// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern void reach_error(void);
_Alignas(16) int g[4] = {11, 22, 33, 44};
__attribute__((noinline)) uintptr_t merge(uintptr_t a, uintptr_t b) { return a | b; }
int main(void) {
  int v = *(int *)merge((uintptr_t)&g[1], 4);
  if (v != 22) reach_error();
  return 0;
}
