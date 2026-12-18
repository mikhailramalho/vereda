// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
pthread_once_t a=PTHREAD_ONCE_INIT, b=PTHREAD_ONCE_INIT;
pthread_once_t *pointer=&a;
int x;
void init(void) { ++x; }
void *worker(void *p) { pthread_once(p,init); return 0; }
int main(void) {
  pthread_t t;
  pthread_once_t *p=__VERIFIER_nondet_int() ? &a : &b;
  pthread_create(&t,0,worker,p);
  pthread_once(p,init);
  pthread_join(t,0);
  if (x!=1) reach_error();
  return 0;
}
