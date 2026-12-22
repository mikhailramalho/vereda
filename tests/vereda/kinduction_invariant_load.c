// RUN: --k-induction --max-k-step 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: --k-induction-parallel --max-k-step 1 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "\(threshold == -3LL\)"
#include <stdlib.h>

extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int threshold = -3;
void check(void) {
  if (threshold >= 0)
    reach_error();
}
int main(void) {
  void *previous = NULL;
  while (__VERIFIER_nondet_int()) {
    free(previous);
    previous = malloc(8);
  }
  check();
}
