// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// The handler runs when the signal is unblocked, which is not modelled.
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void h(int s) { reach_error(); }
int main(void) {
  sigset_t set;
  signal(SIGUSR1, h);
  sigemptyset(&set);
  sigaddset(&set, SIGUSR1);
  sigprocmask(SIG_BLOCK, &set, 0);
  raise(SIGUSR1);
  sigprocmask(SIG_UNBLOCK, &set, 0);
  return 0;
}
