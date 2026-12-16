// RUN: --property-file %S/properties/unreach-call.prp --unwind 4
// EXPECT: ^VERIFICATION UNKNOWN
// A shared copy of an uninitialized local must not guess another identity.
// Native nondeterminism selects the valid creation branch.
#include <pthread.h>
#include "../concurrency_native.h"
int x; pthread_t shared_handle;
void *worker(void *a) { x=1; return 0; }
int main(void) {
 pthread_t first; pthread_create(&first,0,worker,0);
 int valid=__VERIFIER_nondet_int();
 if(valid) pthread_create(&shared_handle,0,worker,0);
 else { pthread_t uninitialized; shared_handle=uninitialized; }
 pthread_join(shared_handle,0); if(!valid) reach_error();
 pthread_join(first,0); if(x!=1) reach_error(); return 0;
}
