// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Byte library operations are outside the ordinary whole-scalar access dialect,
// even if optimization would replace this call with one scalar store.
#include <pthread.h>
#include <string.h>
#include "../concurrency_native.h"
int x=0;
void *worker(void *arg) { memset(&x,0,sizeof x); return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0); }
