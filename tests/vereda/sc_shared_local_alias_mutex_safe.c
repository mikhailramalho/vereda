// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A later disjoint local store must preserve both earlier and initial sources.
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"
int a[2];
pthread_mutex_t lock;
void *worker(void *arg) {
 int i=__VERIFIER_nondet_int(), j=__VERIFIER_nondet_int();
 __VERIFIER_assume(i>=0 && i<2 && j>=0 && j<2);
#ifdef VEREDA_NATIVE
 j=1-i;
#endif
 pthread_mutex_lock(&lock);
 a[i]=7; a[j]=9;
 int earlier=a[i], other=a[1-i];
 if (earlier!=(i==j ? 9 : 7) || other!=(i==j ? 0 : 9)) reach_error();
 pthread_mutex_unlock(&lock);
 return 0;
}
int main(void) {
 pthread_t t;
 pthread_mutex_init(&lock,0);
 pthread_create(&t,0,worker,0); pthread_join(t,0); return 0;
}
