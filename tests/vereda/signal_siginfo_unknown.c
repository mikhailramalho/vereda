// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// What a handler with SA_SIGINFO is given is not modelled.
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void h(int s, siginfo_t *info, void *context) { reach_error(); }
int main(void) {
  struct sigaction a = {0};
  a.sa_sigaction = h;
  a.sa_flags = SA_SIGINFO;
  sigaction(SIGUSR1, &a, 0);
  raise(SIGUSR1);
  return 0;
}
