// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN(?::.*)?$
#include <pthread.h>
#include <stdlib.h>
static int result;
void reach_error(void) { abort(); }
static void *worker(void *p) { result = 42; return p; }
int main(void) {
  pthread_attr_t attr;
  pthread_t thread;
  pthread_attr_init(&attr);
  pthread_attr_setschedpolicy(&attr, SCHED_OTHER);
  pthread_create(&thread, &attr, worker, 0);
  pthread_attr_destroy(&attr);
  pthread_join(thread, 0);
  if (result != 42) reach_error();
  return 0;
}
