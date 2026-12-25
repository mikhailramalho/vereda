// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// getaddrinfo_a does the same with GAI_NOWAIT (#2701).
#define _GNU_SOURCE
#include <netdb.h>
#include <unistd.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void done(union sigval v) { reach_error(); }
int main(void) {
  static struct gaicb request;
  struct gaicb *list[] = {&request};
  struct sigevent e = {0};
  request.ar_name = "localhost";
  e.sigev_notify = SIGEV_THREAD;
  e.sigev_notify_function = done;
  if (getaddrinfo_a(GAI_NOWAIT, list, 1, &e) == 0)
    sleep(1);
  return 0;
}
