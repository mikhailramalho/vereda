// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include "../concurrency_native.h"

// A detached worker can still be waiting for main to release the lock.
#ifdef VEREDA_NATIVE
#undef pthread_create
#endif
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int done;
void *worker(void *arg) {
  pthread_mutex_lock(&lock);
  done = 1;
  pthread_mutex_unlock(&lock);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_mutex_lock(&lock);
  pthread_create(&t, 0, worker, 0);
  pthread_detach(t);
  if (!done) reach_error();
  pthread_mutex_unlock(&lock);
  return 0;
}
