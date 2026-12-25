// RUN: --unwind 70
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <signal.h>
extern void __VERIFIER_error(void);
static int got;
static void handler(int s) { got = s; }
int main(void) {
  struct sigaction a;
  a.sa_handler = handler;
  a.sa_flags = 0;
  sigemptyset(&a.sa_mask); // leaves sa_handler and sa_flags alone
  if (sigaddset(&a.sa_mask, SIGTERM) || sigismember(&a.sa_mask, SIGTERM) != 1 ||
      sigismember(&a.sa_mask, SIGINT) || sigdelset(&a.sa_mask, SIGTERM) ||
      sigismember(&a.sa_mask, SIGTERM) || sigaddset(&a.sa_mask, 65) != -1 || errno != EINVAL)
    __VERIFIER_error();
  sigfillset(&a.sa_mask);
  if (sigismember(&a.sa_mask, 64) != 1 || sigismember(&a.sa_mask, 32))
    __VERIFIER_error();
  sigaction(SIGUSR1, &a, 0);
  raise(SIGUSR1);
  if (got != SIGUSR1)
    __VERIFIER_error();
}
