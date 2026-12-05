// Two executions at the same source site must not reuse a result tuple.
// RUN: -m64 --no-summarize-array-loops --unwind 3
// EXPECT: ^VERIFICATION FAILED$
#include "asm_vmware_balloon.h"
extern void __VERIFIER_assert(int);
int main(void) {
  struct balloon_result r[2];
  for (int i = 0; i < 2; ++i) r[i] = balloon(1, 8);
  __VERIFIER_assert(r[0].status == r[1].status && r[0].cx == r[1].cx &&
                    r[0].dx == r[1].dx && r[0].bx == r[1].bx);
}
