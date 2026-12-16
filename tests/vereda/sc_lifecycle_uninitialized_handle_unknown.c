// RUN: --property-file %S/properties/unreach-call.prp --unwind 4
// EXPECT: ^VERIFICATION UNKNOWN
// An uninitialized slot cannot impersonate another existing thread's identity.
// Native nondeterminism selects the valid creation branch.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=1; return 0; }
int main(void) {
 pthread_t first; volatile pthread_t maybe;
 pthread_create(&first,0,worker,0);
 if(__VERIFIER_nondet_int()) {
  pthread_create((pthread_t *)&maybe,0,worker,0); pthread_join(maybe,0);
 } else {
  pthread_join(maybe,0); reach_error();
 }
 pthread_join(first,0); if(x!=1) reach_error(); return 0;
}
