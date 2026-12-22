// RUN: -m32 --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: No reachable error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  char buf[16];
  while (__VERIFIER_nondet_int())
    snprintf(buf, sizeof buf, "%s%%:%d", "ok", __VERIFIER_nondet_int());
}
