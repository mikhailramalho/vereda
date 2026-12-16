// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Newly admitted synchronization: lock. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
void *worker(void *a) { pthread_mutex_lock(&m); x=1; pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); }
