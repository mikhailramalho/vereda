// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// A free initialized mutex is acquired by trylock.
// Native replay completes workers in create order.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
void *worker(void *p) { int r=pthread_mutex_trylock(&m); if (r==0) reach_error(); pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t a; pthread_create(&a,0,worker,0); pthread_join(a,0); }
