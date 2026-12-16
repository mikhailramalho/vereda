// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// Default dynamic initialization precedes both workers.
// Native replay completes workers in create order.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
int x; pthread_mutex_t m;
void *worker(void *p) { pthread_mutex_lock(&m); x=x+1; pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t a,b; if(pthread_mutex_init(&m,0)) reach_error(); pthread_create(&a,0,worker,0); pthread_create(&b,0,worker,0); pthread_join(a,0); pthread_join(b,0); if (x!=1) reach_error(); }
