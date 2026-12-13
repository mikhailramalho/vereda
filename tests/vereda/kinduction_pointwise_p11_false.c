// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A prefix writer must not expand this unrelated chain of sixteen squares.
#define BUG 1
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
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
  if (n == 0 && h == 12345) reach_error();
  return 0;
}
