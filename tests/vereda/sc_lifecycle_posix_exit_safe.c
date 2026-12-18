// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// POSIX _exit terminates the process and prevents the join from completing.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <unistd.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) {
  x = 1;
  if (x != 1) reach_error();
  _exit(0);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  reach_error();
  return 0;
}
