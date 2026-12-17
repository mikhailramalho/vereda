// RUN: -m32 --no-summarize-array-loops --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --no-summarize-array-loops --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Disable summaries so the proof still exercises the written prefix.
// A prefix writer must not expand this unrelated chain of sixteen squares.
// EXPECT: Loop invariant candidate written prefix
#define BUG 0
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
volatile unsigned p11_result;
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1000000) return 0;
  unsigned *a = malloc(sizeof(unsigned) * (n + 1u));
  if (!a) return 0;
  unsigned i, h = 0;
  for (i = 0; i < n; ++i) a[i] = i * i;
  for (i = 0; i < n; ++i) {
    unsigned v = i + 1;
    v *= v; v *= v; v *= v; v *= v; v *= v; v *= v; v *= v; v *= v;
    v *= v; v *= v; v *= v; v *= v; v *= v; v *= v; v *= v; v *= v;
    h += v;
  }
  if (BUG && n >= 3 && a[2] != 5) reach_error();
  for (i = 0; i < n; ++i)
    if (a[i] != i * i) reach_error();
  p11_result = h; // Keep the entire squaring chain live without a scalar invariant.
  return 0;
}
