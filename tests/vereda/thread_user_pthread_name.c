// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
#include <pthread.h>
static int shared;
static pthread_cond_t condition;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
// This definition has the public signature but application semantics.
int pthread_cond_signal(pthread_cond_t *unused) { ++shared; return 0; }
static void pthread_user_step(void) { pthread_cond_signal(&condition); }
static void *worker(void *unused) {
  pthread_mutex_lock(&mutex);
  pthread_user_step();
  pthread_mutex_unlock(&mutex);
  return 0;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
  return 0;
}
