// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION FAILED$
// Main adds without the lock, so the worker's add can read 1.
#include "sc_posix_review.h"
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int x;
void *worker(void *p) {
  for (;;) {
    pthread_mutex_lock(&m);
    A(__atomic_fetch_add(&x, 1, __ATOMIC_SEQ_CST) == 0);
    __atomic_fetch_sub(&x, 1, __ATOMIC_SEQ_CST);
    pthread_mutex_unlock(&m);
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  for (;;) {
    __atomic_fetch_add(&x, 1, __ATOMIC_SEQ_CST);
    __atomic_fetch_sub(&x, 1, __ATOMIC_SEQ_CST);
  }
}
