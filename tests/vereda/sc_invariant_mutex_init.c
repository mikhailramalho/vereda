// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A mutex set up by pthread_mutex_init protects x as a static one does.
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
  pthread_mutex_lock(&m);
  x = 2;
  pthread_mutex_unlock(&m);
}
