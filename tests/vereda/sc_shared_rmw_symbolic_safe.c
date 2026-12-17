// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// One instruction clock covers every byte read and written by the RMW.
#include <pthread.h>
#include <stdatomic.h>
#include "../concurrency_native.h"
_Atomic int data[2]; int selector;
void *worker(void *arg) { atomic_fetch_add(&data[selector],5); return 0; }
int main(void) {
 pthread_t t; selector=__VERIFIER_nondet_int(); __VERIFIER_assume(selector>=0 && selector<2);
 pthread_create(&t,0,worker,0); pthread_join(t,0);
 if(data[selector] != 5 || data[1-selector]!=0) reach_error(); return 0;
}
