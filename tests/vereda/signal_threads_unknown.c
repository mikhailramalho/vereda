// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// The handler table is not modelled in a program with threads.
#include <pthread.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void h(int s) { reach_error(); }
static void *run(void *arg) { raise(SIGUSR1); return 0; }
int main(void) {
  pthread_t t;
  signal(SIGUSR1, h);
  pthread_create(&t, 0, run, 0);
  pthread_join(t, 0);
  return 0;
}
