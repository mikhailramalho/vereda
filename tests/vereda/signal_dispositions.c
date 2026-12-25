// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// What signal returns and what each disposition does, as glibc: the handler
// stays installed, its signal waits while it runs, and another one does not.
#include <errno.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int n, inner, order;
static void h(int s) { n += s; }
static void again(int s) {
  if (++n < 3) {
    raise(s);
    order = order * 10 + n; // before the signal sent above is handled
  }
}
static void other(int s) {
  raise(SIGUSR2);
  inner = n;
}
static void last(int s) { signal(s, SIG_IGN); }
int main(void) {
  int bad = 0;
  bad |= signal(SIGUSR1, h) != SIG_DFL;
  bad |= raise(SIGUSR1) != 0 || raise(SIGUSR1) != 0 || n != 2 * SIGUSR1;
  bad |= signal(SIGUSR1, SIG_IGN) != h;
  bad |= raise(SIGUSR1) != 0 || n != 2 * SIGUSR1;
  bad |= signal(SIGUSR1, again) != SIG_IGN;
  n = 0;
  raise(SIGUSR1);
  bad |= n != 3 || order != 12;
  signal(SIGUSR1, other);
  signal(SIGUSR2, h);
  n = 0;
  raise(SIGUSR1);
  bad |= inner != SIGUSR2;
  signal(SIGTERM, last);
  raise(SIGTERM);
  raise(SIGTERM);
  raise(SIGCHLD); // ignored by default
  errno = 0;
  bad |= signal(65, h) != SIG_ERR || errno != EINVAL;
  bad |= signal(SIGKILL, h) != SIG_ERR || signal(SIGUSR1, SIG_ERR) != SIG_ERR;
  bad |= raise(65) != -1 || raise(0) != 0;
  if (bad)
    reach_error();
  return 0;
}
