// RUN: -m32 --k-induction --property-file %S/properties/no-overflow.prp
// RUN: -m64 --k-induction --property-file %S/properties/no-overflow.prp
// RUN: -m32 -DBOUNDS --k-induction --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 -DBOUNDS --k-induction --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
extern void __VERIFIER_atomic_begin(void);
extern void __VERIFIER_atomic_end(void);
static pthread_mutex_t mutex;
static pthread_cond_t cond;
#ifdef BOUNDS
static int shared[1];
#else
static int shared = __INT_MAX__;
#endif
static void *worker(void *arg) {
  if (!pthread_mutex_trylock(&mutex)) {
    pthread_cond_wait(&cond, &mutex);
    __VERIFIER_atomic_begin();
#ifdef BOUNDS
    int x = 1;
    shared[x] = 2;
#else
    int x = shared;
    shared = x + 1;
#endif
    __VERIFIER_atomic_end();
    pthread_mutex_unlock(&mutex);
  }
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_mutex_init(&mutex, 0);
  pthread_cond_init(&cond, 0);
  pthread_create(&t, 0, worker, 0);
  pthread_cond_broadcast(&cond);
  pthread_join(t, 0);
  pthread_cond_destroy(&cond);
  return 0;
}
