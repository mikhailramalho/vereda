// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: thread 0
// Main reads either initialization 0 or child write 1. Native completes the child first.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { x = 1; return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); int v = x;
 if (v != 0) reach_error(); pthread_join(t, 0); }

