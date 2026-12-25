// RUN: --unwind 3
// EXPECT: ^VERIFICATION UNKNOWN
// A handler in a program with C11 threads is not modelled, as with pthreads.
#include <signal.h>
#include <threads.h>
extern void __VERIFIER_error(void);
int x;
void handler(int s) { x = 1; }
int worker(void *arg) { return raise(SIGUSR1); }
int main(void) {
  thrd_t t;
  signal(SIGUSR1, handler);
  if (thrd_create(&t, worker, 0) != thrd_success)
    return 0;
  thrd_join(t, 0);
  if (x)
    __VERIFIER_error();
}
