// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The last worker's assume must not specialize another thread's initial read.
#include <pthread.h>
#include <stdint.h>
#include "../concurrency_native.h"
int first=11,second=22;
void *worker(void *arg) { __VERIFIER_assume((uintptr_t)arg!=0); return 0; }
int main(void) {
 pthread_t t; int choose=__VERIFIER_nondet_int(); __VERIFIER_assume(choose>=0 && choose<2);
 int *p=choose ? &first : &second;
 pthread_create(&t,0,worker,(void *)(uintptr_t)choose);
 int value=*p; if(value != (choose ? 11 : 22)) reach_error();
 pthread_join(t,0); return 0;
}
