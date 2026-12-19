// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION FAILED$
// The worker reads the nondet value main stored.
#include "sc_posix_review.h"
#ifdef VEREDA_NATIVE
static int __VERIFIER_nondet_int(void) { return 7; }
#else
int __VERIFIER_nondet_int(void);
#endif
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int x;
void *worker(void *p) {
  for (;;) {
    pthread_mutex_lock(&m);
    A(x != 7);
    pthread_mutex_unlock(&m);
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  for (;;) {
    pthread_mutex_lock(&m);
    x = __VERIFIER_nondet_int();
    pthread_mutex_unlock(&m);
  }
}
