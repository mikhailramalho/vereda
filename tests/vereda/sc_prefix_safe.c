// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Only source is 0. A false assume and blocked join after the check cannot erase its prefix.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { if (x != 0) reach_error(); __VERIFIER_assume(0); return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); __VERIFIER_assume(0); }

