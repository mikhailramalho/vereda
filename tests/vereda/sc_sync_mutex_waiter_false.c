// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// A child cannot acquire a mutex held by main. Native confirms EBUSY and stops that waiting prefix.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
int x; pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
void *worker(void *p) {
#ifdef VEREDA_NATIVE
 if (pthread_mutex_trylock(&m)!=EBUSY) abort();
 __VERIFIER_assume(0);
#else
 pthread_mutex_lock(&m);
#endif
 x=1; pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t a; pthread_mutex_lock(&m); pthread_create(&a,0,worker,0); if (x==0) reach_error(); pthread_mutex_unlock(&m); pthread_join(a,0); }
