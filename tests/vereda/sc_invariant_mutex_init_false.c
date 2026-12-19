// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION FAILED$
// Main writes x without taking the mutex.
#include "sc_posix_review.h"
pthread_mutex_t m;
volatile int x;
void *worker(void *p) {
  for (;;) {
    pthread_mutex_lock(&m);
    x = 1;
    A(x == 1);
    pthread_mutex_unlock(&m);
  }
}
int main(void) {
  pthread_t t;
  pthread_mutex_init(&m, 0);
  pthread_create(&t, 0, worker, 0);
  for (;;)
    x = 2;
}
