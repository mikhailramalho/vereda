// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// No other thread runs inside the atomic section, so the check sees x == 1.
#include "sc_posix_review.h"
#ifdef VEREDA_NATIVE
static pthread_mutex_t section = PTHREAD_MUTEX_INITIALIZER;
static void __VERIFIER_atomic_begin(void) { pthread_mutex_lock(&section); }
static void __VERIFIER_atomic_end(void) { pthread_mutex_unlock(&section); }
#else
void __VERIFIER_atomic_begin(void);
void __VERIFIER_atomic_end(void);
#endif
volatile int x;
void *worker(void *p) {
  for (;;) {
    __VERIFIER_atomic_begin();
    x = 1;
    A(x == 1);
    __VERIFIER_atomic_end();
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  __VERIFIER_atomic_begin();
  x = 2;
  __VERIFIER_atomic_end();
}
