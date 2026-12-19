// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 4
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The SC walk refuses this program, which calls no error function; the
// thread invariant proves it.
// An unbounded nondeterministic worker loop leaves a reachable coverage cut. Native replay terminates safely.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { for(int i=0; i<__VERIFIER_nondet_int(); ++i) x=i; return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); }
