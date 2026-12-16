// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Joining covers all four worker iterations and all schedules.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { for(int i=0;i<4;++i) x=x+1; return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 if(x!=4) reach_error(); return 0; }
