// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// Both symbolic pointers select the same initialized mutex. Native runs workers in create order.
#include <pthread.h>
#include "../concurrency_native.h"
int x, which=1;
pthread_mutex_t a=PTHREAD_MUTEX_INITIALIZER, b=PTHREAD_MUTEX_INITIALIZER;
void *worker(void *arg) { pthread_mutex_t *p=which ? &a : &b; pthread_mutex_lock(p); x=x+1; pthread_mutex_unlock(p); return 0; }
int main(void) { pthread_t u,v; pthread_create(&u,0,worker,0); pthread_create(&v,0,worker,0); pthread_join(u,0); pthread_join(v,0); if (x!=1) reach_error(); }
