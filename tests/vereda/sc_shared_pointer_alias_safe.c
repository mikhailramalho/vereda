// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Joined worker writes must be visible; disjoint bytes retain their initial value.
#include <pthread.h>
#include "../concurrency_native.h"
int a[2], b[2]; int *slot;
void *worker(void *arg) { slot[1]=41; return 0; }
int main(void) {
 pthread_t t; int choice=__VERIFIER_nondet_int();
 slot=choice ? a : b; pthread_create(&t,0,worker,0); pthread_join(t,0);
 if(slot[1] != 41 || (choice ? b[1] : a[1])!=0) reach_error(); return 0;
}
