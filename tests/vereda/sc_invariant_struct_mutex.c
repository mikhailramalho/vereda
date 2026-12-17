// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The thread encoding refuses a mutex inside a struct; the proof does not
// need it and still sees the lock protect x.
#include "sc_posix_review.h"
struct lock {
  pthread_mutex_t mutex;
} l = {PTHREAD_MUTEX_INITIALIZER};
int x = 5;
void *worker(void *p) {
  pthread_mutex_lock(&l.mutex);
  int t = x;
  A(t == 5);
  x = -10;
  A(x == -10);
  x = t;
  pthread_mutex_unlock(&l.mutex);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_mutex_lock(&l.mutex);
  x++;
  A(x == 6);
  x--;
  pthread_mutex_unlock(&l.mutex);
  pthread_join(t, 0);
}
