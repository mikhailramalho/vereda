// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each bounded-loop occurrence creates a new thread despite reusing the handle slot.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=x+1; return 0; }
int main(void) { pthread_t t; for(int i=0;i<3;++i) {
 pthread_create(&t,0,worker,0); pthread_t alias=t; pthread_join(alias,0); }
 if(x!=3) reach_error(); return 0; }
