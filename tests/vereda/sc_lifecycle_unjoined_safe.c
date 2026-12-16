// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The child can finish before main returns; no join is required for that prefix.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=1; if(x!=1) reach_error(); return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); return 0; }
