// RUN: -m32 --unwind 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// One conversion, met again through a phi in the next iteration, sees the
// freed block's address handed back (#1667).
#include <stdint.h>
#include <stdlib.h>

void reach_error(void) { exit(42); }

int main(void) {
  uintptr_t prev = 0;
  for (int i = 0; i < 2; i++) {
    int *p = malloc(4);
    if (!p) return 0;
    uintptr_t a = (uintptr_t)p;
    if (a == prev) reach_error();
    prev = a;
    free(p);
  }
  return 0;
}
