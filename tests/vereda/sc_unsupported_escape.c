// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// Reached excluded construct: escape. Native execution completes without an assertion violation.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *worker(void *a) { *(int *)a = 1; return 0; }
int main(void) { pthread_t t; int local=0; pthread_create(&t, 0, worker, &local); pthread_join(t, 0); }
