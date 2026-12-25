// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// The handler may run at any point after alarm, which is not modelled.
#include <unistd.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void h(int s) { reach_error(); }
int main(void) {
  alarm(1);
  signal(SIGALRM, h);
  pause();
  return 0;
}
