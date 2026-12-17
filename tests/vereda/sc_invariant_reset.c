// RUN: --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "sc_posix_review.h"
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int data;
static void check(int value) { A(value == 8); }
void *worker(void *p) {
  for (;;) {
    pthread_mutex_lock(&m);
    data = 4;
    check(data * 2);
    data++;
    pthread_mutex_unlock(&m);
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_mutex_lock(&m);
  data = 1;
  pthread_mutex_unlock(&m);
}
