// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// abort runs the handler of SIGABRT, and ends the program when it returns.
#include <stdlib.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int n = 1;
static void h(int s) {
  if (n == 1)
    reach_error();
}
int main(void) {
  signal(SIGABRT, h);
  n = 2;
  abort();
}
