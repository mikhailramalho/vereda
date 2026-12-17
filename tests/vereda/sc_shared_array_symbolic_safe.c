// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Joined worker writes must be visible; disjoint bytes retain their initial value.
#include <pthread.h>
#include "../concurrency_native.h"
int data[2], selector;
void *worker(void *arg) { data[selector] = 7; return 0; }
int main(void) {
 pthread_t t; selector=__VERIFIER_nondet_int(); __VERIFIER_assume(selector>=0 && selector<2);
 pthread_create(&t,0,worker,0); pthread_join(t,0);
 if (data[selector] != 7 || data[1-selector]!=0) reach_error(); return 0;
}
