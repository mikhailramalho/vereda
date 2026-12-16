// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread [0-9]+
// EXPECT-NOT: ^State (?!.* thread [0-9]+$).*$
// A private dynamically initialized mutex retains ownership across calls.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
void *worker(void *p) { pthread_mutex_t m; if(pthread_mutex_init(&m,0)) reach_error(); pthread_mutex_lock(&m); int r=pthread_mutex_trylock(&m); if (r==EBUSY) reach_error(); pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t a; pthread_create(&a,0,worker,0); pthread_join(a,0); }
