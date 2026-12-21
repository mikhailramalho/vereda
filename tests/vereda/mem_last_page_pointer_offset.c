// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
char g[4];
void reach_error(void) { __builtin_abort(); }
int main(void) {
  char *q = (char *)((uintptr_t)(g + 3) + 2);
  if (q == 0)
    reach_error();
  return 0;
}
