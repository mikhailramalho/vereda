// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"
#include <stdatomic.h>
int a,b,c,observed;
_Atomic(int *) slot=&a;
void *worker(void *arg) {
 int *expected=&b;
 if(atomic_compare_exchange_strong(&slot,&expected,&c)) observed=1;
 else if(expected==&a) observed=2;
 return 0;
}
int main(void) {
 pthread_t t; pthread_create(&t,0,worker,0); pthread_join(t,0);
 if(observed != 2 || atomic_load(&slot)!=&a) reach_error(); return 0;
}
