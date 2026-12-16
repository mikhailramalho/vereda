// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
// A symbolic address that can leave the object must not certify safety.
int data[2], selector;
void *worker(void *arg) { data[selector]=1; return 0; }
int main(void) {
 pthread_t t; selector=__VERIFIER_nondet_int(); __VERIFIER_assume(selector>=0 && selector<3);
 pthread_create(&t,0,worker,0); pthread_join(t,0); return 0;
}
