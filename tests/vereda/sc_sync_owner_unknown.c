// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Non-owner unlock is outside the default-mutex domain.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
void *worker(void *p) {
#ifdef VEREDA_NATIVE
 pthread_mutex_lock(&m);
#endif
 pthread_mutex_unlock(&m); return 0; }
int main(void) { pthread_t a; pthread_create(&a,0,worker,0); pthread_join(a,0); }
