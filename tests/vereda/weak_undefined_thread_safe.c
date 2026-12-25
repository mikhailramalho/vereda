// Two threads see the same address for an undefined weak symbol.
// RUN: --unwind 1 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
extern void reach_error(void);
extern int w __attribute__((weak));
static int null;
static void *worker(void *arg) {
  null = &w == 0;
  return 0;
}
int main(void) {
  pthread_t t;
  if (pthread_create(&t, 0, worker, 0))
    return 0;
  pthread_join(t, 0);
  if (null != (&w == 0))
    reach_error();
  return 0;
}
