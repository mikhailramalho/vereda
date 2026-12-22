// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Main restores x only after unlocking, so the worker can see 6.
#include "sc_posix_review.h"
struct lock {
  pthread_mutex_t mutex;
} l = {PTHREAD_MUTEX_INITIALIZER};
int x = 5;
void *worker(void *p) {
  pthread_mutex_lock(&l.mutex);
  int t = x;
  A(t == 5);
  pthread_mutex_unlock(&l.mutex);
  return 0;
}
int main(void) {
  pthread_t t;
#ifdef VEREDA_NATIVE
  // Keep the worker out until x is 6. Joining alone only orders the
  // decrement and still lets the worker run before the increment.
  pthread_mutex_lock(&l.mutex);
  pthread_create(&t, 0, worker, 0);
#else
  pthread_create(&t, 0, worker, 0);
  pthread_mutex_lock(&l.mutex);
#endif
  x++;
  pthread_mutex_unlock(&l.mutex);
#ifdef VEREDA_NATIVE
  pthread_join(t, 0); // the failing schedule runs the worker here
  x--;
#else
  x--;
  pthread_join(t, 0);
#endif
}
