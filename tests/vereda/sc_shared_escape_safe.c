// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL
#include <pthread.h>
#include "../concurrency_native.h"
// Global publication admits either pointee while its owning frame is live.
int global; int *slot;
void *worker(void *arg) { *slot=1; return 0; }
int main(void) {
 pthread_t t; int local=0;
 slot=__VERIFIER_nondet_int() ? &global : &local;
 pthread_create(&t,0,worker,0); pthread_join(t,0); return 0;
}
