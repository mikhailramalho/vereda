// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Both threads add and subtract under the lock, so each add reads 0.
#include "sc_posix_review.h"
#ifdef VEREDA_NATIVE
static int __VERIFIER_nondet_int(void) { return 0; }
#else
int __VERIFIER_nondet_int(void);
#endif
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int x;
static void bump(void) {
  pthread_mutex_lock(&m);
  A(__atomic_fetch_add(&x, 1, __ATOMIC_SEQ_CST) == 0);
  __atomic_fetch_sub(&x, 1, __ATOMIC_SEQ_CST);
  pthread_mutex_unlock(&m);
}
void *worker(void *p) {
  while (__VERIFIER_nondet_int())
    bump();
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  while (__VERIFIER_nondet_int())
    bump();
}
