// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Native create completes its child first, forcing the violating schedule in the false twin.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=4; return &x; }
void start(pthread_t *out, const pthread_attr_t *attr) {
 pthread_create(out,attr,worker,0);
}
void *collect(pthread_t handle, void **out) {
 void *value=0; pthread_join(handle,&value); *out=value; return value;
}
int main(void) { pthread_t t; pthread_t *p=&t; void *r=0; void **out=&r;
 start(p,0); void *again=collect(*p,out); if(again!=r) reach_error(); if(r!=&x || x!=4) reach_error(); return 0; }
