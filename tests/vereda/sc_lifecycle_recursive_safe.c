// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Recursion is unwound separately in main and the worker.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
int count(int n) { return n ? 1+count(n-1) : 0; }
void *worker(void *a) { x=count(4); return 0; }
int main(void) { int n=count(3); pthread_t t; pthread_create(&t,0,worker,0);
 pthread_join(t,0); if(x!=4 || n!=3) reach_error(); return 0; }
