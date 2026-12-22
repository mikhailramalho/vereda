// RUN: -m32 --no-summarize-array-loops --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --no-summarize-array-loops --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Bound 1 too small: unwinding assertion loop 0 function main
// EXPECT: ^  SUCCESS +\[main\.assertion\.1\] +line [0-9]+ +reach_error$
// EXPECT: ^  SUCCESS +\[main\.assertion\.2\] +line [0-9]+ +reach_error$
// EXPECT: ^Properties: 2 checked, 2 passed, 0 failed, 0 not checked$
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
    if (y * y == 5)
      reach_error();
  }
  // Keep a loop cut open at bound one so the base solver has the guard DAG.
  // At bound five, n != 0, 1, 2, 3 excludes every value of n. The cut
  // folds away, leaving only the two reach_error checks.
  unsigned n = __VERIFIER_nondet_uint() & 3;
  while (n)
    --n;
  return 0;
}
