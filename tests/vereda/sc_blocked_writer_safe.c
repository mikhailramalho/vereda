// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A child can publish 1 and then block at assume(0), while main still runs.
// Main's sources are 0 and 1; the predicate in the safe twin excludes both.
// Native replay stops the child at its assume, forcing source 1. The property
// is observed before the blocked join, so native cleanup cannot affect it.
#include <pthread.h>
#include "../concurrency_native.h"
int x=0;
void *worker(void *arg) { x=1; __VERIFIER_assume(0); return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); int v=x;
 if (v != 0 && v != 1) reach_error(); pthread_join(t,0); }
