// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION FAILED$
// The check runs after the atomic section, so main can write x first.
#include "sc_posix_review.h"
#ifdef VEREDA_NATIVE
static void __VERIFIER_atomic_begin(void) {}
static void __VERIFIER_atomic_end(void) {}
#else
void __VERIFIER_atomic_begin(void);
void __VERIFIER_atomic_end(void);
#endif
volatile int x;
void *worker(void *p) {
  for (;;) {
    __VERIFIER_atomic_begin();
    x = 1;
    __VERIFIER_atomic_end();
    A(x == 1);
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  for (;;) {
    __VERIFIER_atomic_begin();
    x = 2;
    __VERIFIER_atomic_end();
  }
}
