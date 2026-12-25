// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A signal the program sends to its own process id is handled before kill
// returns (POSIX kill).
#include <unistd.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int n;
static void h(int s) { ++n; }
int main(void) {
  signal(SIGUSR1, h);
  kill(getpid(), SIGUSR1);
  if (n != 1)
    reach_error();
  return 0;
}
