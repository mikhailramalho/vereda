// A handler of exit runs after the last write.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#include <stdlib.h>
static int s;
static void last(void) {
  if (s > 2)
    reach_error();
}
int main(void) {
  atexit(last);
  while (__VERIFIER_nondet_int())
    s = 2;
  exit(0);
}