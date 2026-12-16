// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// SC fetch-add is indivisible and the joined result is two.
// Native replay completes workers in create order.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
int x;
void *worker(void *p) { __atomic_fetch_add(&x,1,__ATOMIC_SEQ_CST); return 0; }
int main(void) { pthread_t a,b;  pthread_create(&a,0,worker,0); pthread_create(&b,0,worker,0); pthread_join(a,0); pthread_join(b,0); if (x!=1) reach_error(); }
