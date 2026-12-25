// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// The default action of most signals ends the program; SIGCHLD's does nothing.
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  raise(SIGCHLD);
  reach_error();
  return 0;
}
