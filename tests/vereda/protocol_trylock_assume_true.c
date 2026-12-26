// RUN: -m32 --unwind 3 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
// EXPECT: Protocol invariant excludes every conflicting access pair
#include <pthread.h>
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
int data;
extern void __VERIFIER_assume(int);
static void *worker(void *arg) {
  for (;;) {
    int acquired = pthread_mutex_trylock(&mutex) == 0;
    __VERIFIER_assume(acquired);
    data = 1;
    pthread_mutex_unlock(&mutex);
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  for (;;) {
    pthread_mutex_lock(&mutex);
    data = 2;
    pthread_mutex_unlock(&mutex);
  }
}
