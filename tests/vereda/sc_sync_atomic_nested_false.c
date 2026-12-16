// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// Nested markers keep ownership until the outer end.
// Native replay completes workers in create order.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
int x;
void __VERIFIER_atomic_increment(void) { __VERIFIER_atomic_begin(); x=x+1; __VERIFIER_atomic_end(); }
void *worker(void *p) { __VERIFIER_atomic_begin(); __VERIFIER_atomic_increment(); __VERIFIER_atomic_end(); return 0; }
int main(void) { pthread_t a,b;  pthread_create(&a,0,worker,0); pthread_create(&b,0,worker,0); pthread_join(a,0); pthread_join(b,0); if (x!=1) reach_error(); }
