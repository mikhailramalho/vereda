// RUN: --property unreach-call --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// raise runs the handler signal installed before it returns (#2637), and the
// induction step sees it.
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
static void h(int x) { s = 1; }
int main(void) {
  signal(SIGUSR1, h);
  while (__VERIFIER_nondet_int()) {
    raise(SIGUSR1);
    if (s != 1)
      reach_error();
    s = 0;
  }
  return 0;
}
