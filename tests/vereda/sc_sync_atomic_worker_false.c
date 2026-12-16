// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// An atomic function used directly as the pthread entry retains its wrapper. Native runs workers in create order.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *__VERIFIER_atomic_worker(void *p) { x=x+1; return 0; }
int main(void) { pthread_t a,b; pthread_create(&a,0,__VERIFIER_atomic_worker,0); pthread_create(&b,0,__VERIFIER_atomic_worker,0); pthread_join(a,0); pthread_join(b,0); if (x!=1) reach_error(); }
