// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Internal thread identities are opaque: their numeric values are not C values.
// A native pthread handle is nonzero, but the verifier must not expose its own IDs.
#include <pthread.h>
#include "../concurrency_native.h"
void *worker(void *arg) { return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0);
 if (t == 0) reach_error(); pthread_join(t,0); }
