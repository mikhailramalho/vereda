// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
char g[4];
char *rebuilt = (char *)((uintptr_t)g + 4096);
volatile int choose = 1;
void reach_error(void) { __builtin_abort(); }
int main(void) {
  uintptr_t a = (uintptr_t)g + 4096;
  uintptr_t b = (uintptr_t)(g + 3) + 2;
  char *q = (char *)(choose ? a : b);
  if (!q || !rebuilt)
    reach_error();
  for (int i = 0; i < 2; ++i) {
    if (!q)
      reach_error();
    q = (char *)b;
  }
  return 0;
}
