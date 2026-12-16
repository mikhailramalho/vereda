// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER;
// A release clears the local ownership certificate. Native omits the invalid second release.
void *worker(void *p) { pthread_mutex_lock(&m); pthread_mutex_unlock(&m);
#ifndef VEREDA_NATIVE
 pthread_mutex_unlock(&m);
#endif
 return 0; }
int main(void) { pthread_t a; pthread_create(&a,0,worker,0); pthread_join(a,0); }
