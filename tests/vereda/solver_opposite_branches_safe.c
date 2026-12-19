// RUN: -m32 --no-pdr --no-summarize-array-loops --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --no-pdr --no-summarize-array-loops --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^Properties: 3 checked, 3 passed, 0 failed, 0 not checked$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Squares modulo eight are 0, 1 or 4. Only the twin with 9 can fail.
// Keep this regression on the base solver's guarded-query path.
#include <stdlib.h>
void reach_error(void) { abort(); }
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  if (__VERIFIER_nondet_int()) {
    unsigned x = __VERIFIER_nondet_uint();
    if (x * x == 3)
      reach_error();
  } else {
    unsigned y = __VERIFIER_nondet_uint();
    if (y * y == 5)
      reach_error();
  }
  // Keep a loop cut open at bound one so the base solver has the guard DAG.
  unsigned n = __VERIFIER_nondet_uint() & 3;
  while (n)
    --n;
  return 0;
}
