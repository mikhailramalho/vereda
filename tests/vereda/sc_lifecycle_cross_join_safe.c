// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A second worker joins the first using a copied shared handle and observes its result.
// Native replay completes each child before create returns, forcing this schedule.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int x; pthread_t child_handle;
void *child(void *a) { x=3; return &x; }
void collect(pthread_t handle, void **result) {
 if(pthread_join(handle,result)!=0) reach_error();
}
void *joiner(void *a) { void *r=0; pthread_t alias=child_handle;
 collect(alias,&r); if(x!=3 || r!=&x) reach_error(); return 0; }
int main(void) { pthread_t t; pthread_create(&child_handle,0,child,0);
 pthread_create(&t,0,joiner,0); collect(t,0); return 0; }
