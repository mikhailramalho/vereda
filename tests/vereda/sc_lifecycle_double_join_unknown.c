// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 2
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
void *worker(void *a) { return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0);
#ifndef VEREDA_NATIVE
pthread_join(t,0); pthread_join(t,0);
#else
 pthread_join(t,0);
#endif
 return 0; }
