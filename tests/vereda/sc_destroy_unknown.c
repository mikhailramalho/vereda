// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
void *worker(void *unused) {
  pthread_mutex_lock(&lock);
  pthread_mutex_unlock(&lock);
  return 0;
}
int main(void) {
  pthread_t t;
#ifndef VEREDA_NATIVE
  pthread_mutex_destroy(&lock);
#endif
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
