// RUN: -m32 --property unreach-call --k-induction
// RUN: -m64 --property unreach-call --k-induction
// EXPECT: No reachable error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  char buf[16];
  while (__VERIFIER_nondet_int())
    snprintf(buf, sizeof buf, "%s%%:%d", "ok", __VERIFIER_nondet_int());
}
