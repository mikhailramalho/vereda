// RUN: --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: --property-file %S/properties/unreach-call.prp --unwind 1 --no-unwinding-assertions
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
int x;
void *worker(void *a) { for(int i=0;i<4;++i) x=i; return 0; }
int main(void) { pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 if(x!=3) reach_error(); return 0; }
