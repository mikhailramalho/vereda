// NATIVE: BLOCK
// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// RUN: -m32 --k-induction --termination --prune-const-writes
// RUN: -m64 --k-induction --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include "../concurrency_native.h"
#ifdef VEREDA_NATIVE
static unsigned __VERIFIER_nondet_uint(void) { static unsigned n; return n++ < 3; }
#else
extern unsigned __VERIFIER_nondet_uint(void);
#endif
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1000) return 0;
  for (unsigned i = 0; i < n; ++i) {
    pthread_mutex_lock(&m);
    pthread_mutex_lock(&m);
    pthread_mutex_unlock(&m);
  }
  return 0;
}
