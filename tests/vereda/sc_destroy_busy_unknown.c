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
  (void)unused;
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_mutex_lock(&lock);
#ifndef VEREDA_NATIVE
  pthread_mutex_destroy(&lock);
#endif
  pthread_mutex_unlock(&lock);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
