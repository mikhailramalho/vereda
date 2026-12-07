// The inductive step havocs r1 and r2 over the objects they can name (#1043),
// not only their loop-entry targets.
#include <assert.h>
int __VERIFIER_nondet_int();
int main() {
  int x = __VERIFIER_nondet_int(); // input
  int y = __VERIFIER_nondet_int(); // input
  int z = __VERIFIER_nondet_int(); // input
  int* r1 = &x;
  int* r2 = &y;
  while( z>0 ) {
    int* tmp = r1;
    r1 = r2;
    r2 = tmp;
    z = z-1;
    assert(*r1 == x || *r1 == y); 
  }
  return 0;
}
// Imported from ESBMC regression/incremental-smt/incremental-09
// RUN: --k-induction --solver z3 --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
