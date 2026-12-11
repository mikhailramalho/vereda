// A bounded aligned address addition becomes or disjoint in LLVM.
// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
_Alignas(16) int g[4] = {11, 22, 33, 44};
int main(void) {
  uintptr_t a = (uintptr_t)g + 4 * (__VERIFIER_nondet_uint() % 4);
  int v = *(int *)a;
  if (v != g[0])
    reach_error();
  return 0;
}
