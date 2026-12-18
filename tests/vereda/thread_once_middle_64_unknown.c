// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include "../concurrency_native.h"
pthread_once_t a=PTHREAD_ONCE_INIT,b=PTHREAD_ONCE_INIT;
int ordinary;
void init(void) {}
void *worker(void *p) { return 0; }
int main(void) {
  pthread_t t; pthread_create(&t,0,worker,0);
  pthread_once_t *p=__VERIFIER_nondet_int() ? &a : (pthread_once_t *)((char *)&b+1);
  pthread_once(p,init); pthread_join(t,0);
}
