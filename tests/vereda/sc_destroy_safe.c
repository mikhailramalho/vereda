// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
struct wrapper { pthread_mutex_t mutex; } lock = {PTHREAD_MUTEX_INITIALIZER};
int value;
void *worker(void *unused) {
  pthread_mutex_lock(&lock.mutex);
  value++;
  pthread_mutex_unlock(&lock.mutex);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  worker(0);
  pthread_join(t, 0);
  if (pthread_mutex_destroy(&lock.mutex) || value != 2) reach_error();
}
