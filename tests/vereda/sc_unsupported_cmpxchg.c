// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Newly admitted synchronization: cmpxchg. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { int old=0; __atomic_compare_exchange_n(&x, &old, 1, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); return 0; }
int main(void) { pthread_t t; pthread_create(&t, 0, worker, 0); pthread_join(t, 0); }
