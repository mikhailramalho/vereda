// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// Exactly one CAS changes zero to one; the other observes one.
// Native replay completes workers in create order.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
int x;
void *worker(void *p) { int old=0; int ok=__atomic_compare_exchange_n(&x,&old,1,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST); if (!ok && old!=1) reach_error(); return 0; }
int main(void) { pthread_t a,b;  pthread_create(&a,0,worker,0); pthread_create(&b,0,worker,0); pthread_join(a,0); pthread_join(b,0); if (x!=0) reach_error(); }
