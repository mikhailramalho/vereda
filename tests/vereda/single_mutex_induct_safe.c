// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
#ifdef VEREDA_NATIVE
static unsigned __VERIFIER_nondet_uint(void) { static unsigned n; return n++ < 3; }
#else
extern unsigned __VERIFIER_nondet_uint(void);
#endif
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int main(void) {
  unsigned x = 0;
  pthread_mutex_lock(&m);
  while (__VERIFIER_nondet_uint()) {
    if (x) pthread_mutex_lock(&m);
    pthread_mutex_unlock(&m);
    x = 1;
    if (x >= 2) reach_error();
  }
  return 0;
}
