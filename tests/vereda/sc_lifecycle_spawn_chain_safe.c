// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Native create completes its child first, forcing the violating schedule in the false twin.
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { x=x+1; if(x<3) { pthread_t t;
 pthread_create(&t,0,worker,0); pthread_join(t,0); } return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 if(x!=3) reach_error(); return 0; }
