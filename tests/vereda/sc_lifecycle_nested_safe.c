// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A worker creates and joins a child, forwarding its global-address result.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x;
void *child(void *a) { x=9; return a; }
void *worker(void *a) { pthread_t t; void *r=0;
 pthread_create(&t,0,child,a); pthread_join(t,&r);
 if(r!=a) reach_error(); return r; }
int main(void) { pthread_t t; void *r=0; pthread_create(&t,0,worker,&x);
 pthread_join(t,&r); if(x!=9 || r!=&x) reach_error(); return 0; }
