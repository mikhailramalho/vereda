// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
// A deferred alias must not expose the verifier's numeric pthread identity.
pthread_t handle; pthread_t *slot=&handle;
void *worker(void *arg) { return 0; }
int main(void) {
 pthread_create(&handle,0,worker,0); pthread_join(handle,0);
#ifndef VEREDA_NATIVE
 if(*slot==1) reach_error();
#endif
 return 0;
}
