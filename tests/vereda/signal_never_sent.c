// RUN: --property unreach-call --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A handler for a signal the program never sends is not run, and does not
// stop a proof.
#include <unistd.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void h(int s) { reach_error(); }
int main(void) {
  signal(SIGINT, h);
  signal(SIGABRT, SIG_IGN);
  alarm(5);
  while (__VERIFIER_nondet_int())
    ;
  return 0;
}
