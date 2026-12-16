// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The join orders the child's whole scalar writes before both reads, so f
// must be 2.5 and flag must be 1. The native harness forces that same execution.
#include <pthread.h>
#include "../concurrency_native.h"
float f=1.5f;
_Bool flag=0;
void *worker(void *arg) { f=2.5f; flag=1; return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 if (f != 2.5f || !flag) reach_error(); }
