// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// pthread_exit in a helper terminates the worker and supplies the join result.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
void stop(void *a) { x=5; pthread_exit(a); x=99; }
void *worker(void *a) { stop(a); reach_error(); return 0; }
int main(void) { pthread_t t; void *r=0; pthread_create(&t,0,worker,&x);
 pthread_join(t,&r); if(x!=5 || r!=&x) reach_error(); return 0; }
