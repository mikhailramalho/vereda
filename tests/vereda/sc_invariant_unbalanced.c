// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION UNKNOWN
// A new atomic section on every back edge makes the control product infinite.
#include <pthread.h>
#ifdef VEREDA_NATIVE
static void __VERIFIER_atomic_begin(void) {}
#else
extern void __VERIFIER_atomic_begin(void);
#endif
volatile unsigned rounds;
void *worker(void *p) {
  for (;;) {
    __VERIFIER_atomic_begin();
    ++rounds;
#ifdef VEREDA_NATIVE
    return 0;
#endif
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
