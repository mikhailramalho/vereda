// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Native create completes its child first, forcing the violating schedule in the false twin.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *first(void *a) { x=1; return 0; }
void *second(void *a) { x=2; return 0; }
int main(void) { pthread_t t; int choice=__VERIFIER_nondet_int();
 if(choice) pthread_create(&t,0,first,0); else pthread_create(&t,0,second,0);
 pthread_join(t,0); if(x!=(choice?1:2)) reach_error(); return 0; }
