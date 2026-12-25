// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// A program compiled for strict ISO C calls __sysv_signal: the handler is
// reset before it runs, so the second raise ends the program.
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern void (*__sysv_signal(int, void (*)(int)))(int);
static int n;
static void h(int s) { ++n; }
int main(void) {
  __sysv_signal(SIGUSR1, h);
  raise(SIGUSR1);
  if (n != 1)
    reach_error();
  __sysv_signal(SIGUSR1, h);
  raise(SIGUSR1);
  reach_error();
  return 0;
}
