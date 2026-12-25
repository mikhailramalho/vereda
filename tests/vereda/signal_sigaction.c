// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// sigaction shares signal's table; SA_RESETHAND resets the handler.
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int n;
static void h(int s) { ++n; }
int main(void) {
  struct sigaction a = {0}, old;
  a.sa_handler = h;
  a.sa_flags = SA_RESETHAND;
  sigaction(SIGUSR1, &a, 0);
  sigaction(SIGUSR1, 0, &old);
  if (old.sa_handler != h)
    reach_error();
  raise(SIGUSR1);
  sigaction(SIGUSR1, 0, &old);
  if (old.sa_handler != SIG_DFL || n != 1)
    reach_error();
  return 0;
}
