// RUN: -m32 --no-summarize-array-loops --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --no-summarize-array-loops --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^Properties: (1 checked, 0 passed, 1 failed, 2 not checked|2 checked, 1 passed, 1 failed, 1 not checked)$
// EXPECT: FAILED +\[main\.assertion\.2\]
// EXPECT: ^VERIFICATION FAILED$
// Squares modulo eight are 0, 1 or 4. Only the twin with 9 can fail.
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
    if (y * y == 9)
      reach_error();
  }
  // Keep a loop cut open at bound one so the base solver has the guard DAG.
  unsigned n = __VERIFIER_nondet_uint() & 3;
  while (n)
    --n;
  return 0;
}
