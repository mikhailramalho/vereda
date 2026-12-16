// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// Self-lock blocks: later code is unreachable. Native trylock confirms the forced blocked prefix.
// Native replay completes workers in create order.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
void *worker(void *p) { pthread_mutex_lock(&m); if (1) reach_error();
#ifdef VEREDA_NATIVE
 if (pthread_mutex_trylock(&m)!=EBUSY) abort();
 __VERIFIER_assume(0);
#else
 pthread_mutex_lock(&m);
#endif
 reach_error(); return 0; }
int main(void) { pthread_t a; pthread_create(&a,0,worker,0); pthread_join(a,0); }
