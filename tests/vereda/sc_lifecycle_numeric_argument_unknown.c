// RUN: --property-file %S/properties/unreach-call.prp --unwind 4
// EXPECT: ^VERIFICATION UNKNOWN
// Numeric values cannot guess the verifier's opaque occurrence identities.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=1; return 0; }
void collect(pthread_t handle) { pthread_join(handle,0); }
int main(void) {
 pthread_t first,second; pthread_create(&first,0,worker,0);
 pthread_create(&second,0,worker,0); collect(second);
#ifdef VEREDA_NATIVE
 collect(first);
#else
 collect(1);
#endif
 if(x!=1) reach_error(); return 0;
}
