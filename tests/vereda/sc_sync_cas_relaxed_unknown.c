// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A relaxed failure ordering remains UNKNOWN even if the result is unused.
#include <pthread.h>
#include <errno.h>
#include "../concurrency_native.h"
int x;
void *worker(void *p) { int expected=0; __atomic_compare_exchange_n(&x,&expected,1,0,__ATOMIC_SEQ_CST,__ATOMIC_RELAXED); return 0; }
int main(void) { pthread_t a; pthread_create(&a,0,worker,0); pthread_join(a,0); }
