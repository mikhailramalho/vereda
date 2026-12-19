// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// exit ends the process unless the check sees v == 0.
#include "sc_posix_review.h"
#include <stdlib.h>
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int x;
void *worker(void *p) {
  for (;;) {
    pthread_mutex_lock(&m);
    int v = x;
    if (v != 0)
      exit(0);
    A(v == 0);
    pthread_mutex_unlock(&m);
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  for (;;) {
    pthread_mutex_lock(&m);
    x = 2;
    pthread_mutex_unlock(&m);
  }
}
